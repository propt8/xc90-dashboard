"""Build from two external, pinned source trees. See README.md."""
from pathlib import Path
from concurrent.futures import ThreadPoolExecutor
import sys, subprocess, shutil, tempfile, json, re, os
from PIL import Image, ImageDraw

root = Path(__file__).resolve().parent
spa, slint = [Path(p).resolve() for p in sys.argv[1:]]
sdk = slint / 'OpenIHU/sdk'
shared = slint / 'apps/slint-showcase/host'
sys.path.insert(0, str(spa / 'ihu'))
import toolchain as tc

def run(*args):
    subprocess.run(args, check=True)

def icons(pkg):
    im = Image.new("RGBA", (704,704))
    d = ImageDraw.Draw(im)
    d.rounded_rectangle((0,0,703,703),155,fill='#102639')
    for x,y,c in [(124,360,'#69ecd7'),(235,230,'#69ecd7'),(346,290,'#84d5ff'),(457,126,'#84d5ff')]:
        d.rounded_rectangle((x,y,x+72,494),34,fill=c)
    d.rounded_rectangle((102,545,586,573),14,fill='#e8f4ff')
    for name,size in [('app_pane',84),('icon',84),('mini',80),('tile',176)]:
        im.resize((size,size),Image.Resampling.LANCZOS).save(pkg / (name+'.png'))

def write_version_files():
    # Keep the standalone desktop preview and native log writers in sync with the manifest.
    config = (root/'app.conf').read_text(encoding='utf-8')
    version, = re.findall(r'^VersionName[ \t]*=[ \t]*([0-9A-Za-z.+-]+)[ \t]*$', config, re.M)
    note = '// Generated from app.conf by build.py.\n'
    files = {
        'src/qml/Version.js': note + f'var name = "{version}"\n',
        'src/version.h': note + f'#pragma once\n#define XC90_VERSION "{version}"\n#define XC90_VERSION_W L"{version}"\n'
    }
    for name, content in files.items():
        path = root/name
        if not path.exists() or path.read_text(encoding='utf-8') != content:
            path.write_text(content, encoding='utf-8')

def build(out):
    write_version_files()
    # A local source build never transmits without an explicitly selected receiver.
    receiver = os.environ.get("XC90_INBOX", "")
    if receiver and not re.fullmatch(r"[a-z0-9](?:[a-z0-9-]{0,61}[a-z0-9])?", receiver):
        raise ValueError("Invalid webhook.cool subdomain")
    t = tc.Ihu(str(sdk), str(out))
    t.imports('coredll', [sdk / 'spec/coredll.spec'])
    t.cxx_imports('qt', shared / 'qt.imports')
    br = slint/'third_party/bearssl'
    tls = ['-isystem',shared/'net/libc','-I',br/'inc','-I',br/'src',
           '-DBR_USE_WIN32_RAND=0','-DBR_USE_WIN32_TIME=0','-DBR_USE_UNIX_TIME=0',
           '-DBR_USE_URANDOM=0','-DBR_USE_GETENTROPY=0','-DBR_LE_UNALIGNED=0','-DBR_BE_UNALIGNED=0']
    def crypto(src):
        obj = str(out/('_'.join(src.relative_to(br).parts)+'.o'))
        run(*t.cc,*t.cflags,*tls,'-w','-c',src,'-o',obj)
        return obj
    with ThreadPoolExecutor(max_workers=5) as pool:
        objs = list(pool.map(crypto, sorted((br/'src').rglob('*.c'))))
    for src in [root/'src/host.cpp',root/'src/https.c',shared/'net/roots.c',shared/'rt64.c',sdk/'crt/crt0.c',sdk/'crt/ihulib.c',sdk/'crt/entry.s']:
        obj = str(out/(src.stem+'.o'))
        flags = [] if src.suffix == '.s' else t.cflags + (tls if src.name in ('roots.c','https.c') else [])
        cpp = src.suffix == '.cpp'
        if cpp:
            flags = [*flags, '-DXC90_INBOX="' + receiver + '"']
        run(*(t.cxx if cpp else t.cc),*flags,*(t.cxxflags if cpp else []),'-I',shared,'-c',src,'-o',obj)
        objs.append(obj)
    pkg = out / 'pkg'
    pkg.mkdir()
    exe = str(pkg / 'Dashboard.exe')
    tc.run_rsp(tc.zig('lld-link'), ['/machine:arm','/filealign:0x1000','/subsystem:windows','/entry:ihu_arm_entry',
         '/nodefaultlib','/base:0x10000','/merge:.rdata=.data','/Brepro','/out:'+exe]+objs+t.libs['qt']+t.libs['coredll'], str(out))
    run(sys.executable,sdk/'tools/ihu-cefix.py',exe)
    run(sys.executable,slint/'tools/ihu-a9-check.py',exe)
    tc.check(exe)
    icons(pkg)
    shutil.copytree(root/'src/qml',pkg/'qml')
    shutil.copy(root/'NOTICE.txt',pkg)
    run(sys.executable,slint/'tools/ihu-manifest.py',root/'app.conf',pkg)
    tool = spa/'tools/repo-tool.py'
    run(sys.executable,tool,'add',root,pkg,'--icon',pkg/'tile.png')
    if json.loads((root/'spappstore.json').read_text())['discoverable'] is not False:
        raise ValueError('Discovery must be off')
    run(sys.executable,tool,'check',root)

if __name__ == '__main__':
    with tempfile.TemporaryDirectory() as work:
        build(Path(work))
