"""Exercise the packaged ARM binary with sensus-slint's HMI simulator."""
from pathlib import Path
import tempfile, subprocess, sys, json, zipfile

root = Path(__file__).resolve().parent
sim = Path(sys.argv[1]).resolve() / 'sim/ihu-tile-sim.py'
index = json.loads((root/'spappstore.json').read_text())
assert index['discoverable'] is False
entry, = index['apps']
assert entry['id'] == '0x000000D8'
with tempfile.TemporaryDirectory() as tmp:
    path = Path(tmp)
    with zipfile.ZipFile(root / entry['url']) as package:
        m = package.read('ManifestFile.ini').decode('utf-16')
        assert 'ServiceProcessName' not in m
        assert 'ViewProcessName = "Dashboard.exe"' in m
        for file in (root/'src/qml').glob('*.qml'):
            assert package.read('qml/'+file.name) == file.read_bytes()
        package.extractall(path/'pkg')
    for cpu in ['a9','a15']:
        car = path / cpu
        if cpu=='a15':
            (car / 'UH1').mkdir(parents=True)
            (car / 'UH1/XC90-test-1.csv').write_text('keep')
            (car / 'Windows').mkdir()
            (car / 'Windows/NDeviceLib.dll').touch()
        (car / 'HDD3/Qt/0x000000D8/data').mkdir(parents=True)
        cmd = [sys.executable,'-u','-X','faulthandler',str(root/"sim_trip.py"),str(sim),str(path / 'pkg/Dashboard.exe'),'--id','0xD8','--root',str(car),'--cpu',cpu]
        cmd += '--state 0.3,3 --signal 1,wantsFullScreen --state 16.9,3 --state 17.2,2 --state 17.8,3 --close-at 19 --exit-after 23'.split()
        if cpu == "a9":
            cmd += ["--without","qtvictoriaif.dll"]
        proc = subprocess.run(cmd,text=True,capture_output=True,timeout=60)
        log = proc.stdout + proc.stderr
        if proc.returncode or any(s in log for s in ('PROBLEM','ERROR','NOT ')) or not all(
            s in log for s in ('asking for full screen','state 4','hidden','first frame',"tile text 'XC90 Dashboard'")):
            sys.exit(f'Simulator exit {proc.returncode}\n{log}')
        readings=[int(x.split()[-1]) for x in log.splitlines() if x.startswith('TEST: reading') and not x.endswith(' 0')]
        assert len(readings)>=12,log
        assert 'TEST: sendingCount 1\n' in log and 'TEST: sendingCount 12' in log,log
        assert 'TEST: syncState 4' in log,log
        assert "sim: --exit-after reached" not in log,log
        if b".webhook.cool" in (path/'pkg/Dashboard.exe').read_bytes() and 'TEST: refused outgoing HTTPS' in log:
            assert 'TEST: syncState 5' in log,log
            assert log.count('TEST: refused outgoing HTTPS')==4,log
        if cpu=='a15':
            assert readings[:3]==[1,1,-4],log
            assert log.count('TEST: listener added')==log.count('TEST: listener removed')==2,log
        else:
            assert all(x==-1 for x in readings),log
        print(cpu,'OK: automatic collection, rejected transport, hide, reopen')
