"""Exercise the packaged ARM binary with sensus-slint's HMI simulator."""
from pathlib import Path
import csv, tempfile, subprocess, sys, json, zipfile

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
        cmd += '--state 0.3,3 --signal 1,wantsFullScreen --signal 1.15,beginTrip --signal 1.25,readTrip --signal 1.5,readTrip --signal 1.75,readTrip'.split()
        for when in ([1.9,2.1,2.3,2.5] if cpu=='a9' else [2.4]):
            cmd += ['--signal',f'{when},saveTrip']
        if cpu=='a15':
            cmd += ['--signal','2.65,beginTrip']
            for i in range(12):
                cmd += ['--signal',f'{2.8+0.12*i},readTrip']
            cmd += ['--signal','4.3,saveTrip','--signal','4.4,setHook','--signal','4.55,uploadTrip']
        cmd += '--state 4.75,3 --signal 4.85,readTrip --state 5,2 --state 5.5,3 --exit-after 6'.split()
        if cpu == "a9":
            cmd += ["--without","qtvictoriaif.dll"]
        proc = subprocess.run(cmd,text=True,capture_output=True,timeout=60)
        log = proc.stdout + proc.stderr
        if proc.returncode or any(s in log for s in ('PROBLEM','ERROR','NOT ')) or not all(
            s in log for s in ('asking for full screen','state 4','hidden','first frame',"tile text 'XC90 Dashboard'")):
            sys.exit(f'Simulator exit {proc.returncode}\n{log}')
        observed = [int(x.split()[-1]) for x in log.splitlines() if x.startswith("TEST: status")]
        expected = [-1,-1,-1,-5] if cpu=="a9" else [1,1,-4]+[1]*12+[-5]
        if observed != expected or log.count("TEST: init") != int(cpu=="a15"):
            sys.exit(log)
        if cpu=='a15':
            assert log.count('TEST: refused outgoing HTTPS')==1,log
            assert 'TEST: syncError 4' in log and 'TEST: syncState 4' in log,log
        else:
            assert 'TEST: refused outgoing HTTPS' not in log
        print(cpu,"OK: diagnostic responses",observed)
        saves=[int(x.split()[-1]) for x in log.splitlines() if x.startswith('TEST: usbStatus')]
        assert saves==([-1,-2,-3,1] if cpu=='a9' else [2,3]),log
        if cpu=='a15': assert (car/'UH1/XC90-test-1.csv').read_text()=='keep'
        with (car/f'UH1/XC90-test-{1 if cpu=='a9' else 2}.csv').open() as f:
            data=list(csv.DictReader(f))
        assert len(data)==3 and [int(r['status']) for r in data]==expected[:3],data
        assert data[-1]['current_fuel_raw']=='' and data[-1]['range_raw']==''
        assert data[0]['current_fuel_raw']==('61' if cpu=='a15' else '')
        for r in data:
            assert r['ndevicelib_file']==('visible' if cpu=='a15' else 'not_visible')
            assert r['af85_status']==r['af86_status']=='no_reader'
        if cpu=='a15':
            with (car/'UH1/XC90-test-3.csv').open() as f:
                complete=list(csv.DictReader(f))
            assert [int(r['sample']) for r in complete]==list(range(1,13))
            assert [int(r['current_fuel_raw']) for r in complete]==list(range(64,76))
            assert log.count('TEST: listener added')==log.count('TEST: listener removed')==2,log
            first,partial,malformed=complete[:3]
            assert [first[k] for k in ('light0_raw','light4_raw','tyre1_raw','tyre2_raw','tyre3_raw','tyre4_raw')]==list("101234"),first
            assert [first[k] for k in ('temp_unit','clock_format','locale_speed_unit')]==list("101"),first
            assert first['extension_status']=='1' and first['air_raw']=='13',first
            assert partial['extension_status']=='2' and partial['door2_raw']=='2' and partial['door3_raw']=='',partial
            assert malformed['extension_status']=='-4' and malformed['door1_raw']=='',malformed
            assert first['motion_status']=='0' and first['speed_raw']=='',first
            assert partial['motion_status']=='1' and partial['speed_raw']=='37' and partial['heading_raw']=='148',partial
            assert all(r['motion_status']=='0' and r['speed_raw']==r['heading_raw']=='' for r in complete[2:])
            assert '1234567' not in str(complete) and '7654321' not in str(complete)
            times=[int(r['elapsed_ms']) for r in complete]
            assert times==sorted(times) and times[-1]>times[0]
        print(cpu,'OK: CSV records and USB status',saves)
        print(cpu,'OK: tile, full screen, hide, reopen, exit')
