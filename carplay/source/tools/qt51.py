#!/usr/bin/env python3
"""Writes tests/qt51.json: what each QML type of QtQuick 2.0 has in Qt 5.1.1, the radio's Qt.
usage: qt51.py <folder with the sources of qtdeclarative v5.1.1>"""
import json, re, sys
from pathlib import Path

top = Path(sys.argv[1])
classes = {}
for f in [*top.glob('src/quick/**/*_p.h'), *top.glob('src/quick/**/*.h'), *top.glob('src/qml/**/*_p.h')]:
    text = re.sub(r'//[^\n]*|/\*.*?\*/', '', f.read_text(errors='replace'), flags=re.S)
    heads = list(re.finditer(r'^class\s+(?:Q_\w+\s+)?(\w+)\s*(?:final\s*)?(?::\s*public\s+(\w+)[^{;]*)?\{', text, re.M))
    for i, h in enumerate(heads):
        body = text[h.end():heads[i+1].start() if i+1 < len(heads) else len(text)]
        props = []
        for p in re.finditer(r'Q_(?:PRIVATE_)?PROPERTY\((.*?)\)\s*$', body, re.M | re.S):
            said = ' '.join(p[1].split())
            name = re.search(r'([\w]+)\s+(?:READ|MEMBER)\b', said)
            if name and 'REVISION' not in said:          # those need a later import
                props.append(name[1])
        signals = []
        for s in re.finditer(r'(?:Q_SIGNALS|signals)\s*:(.*?)(?=^\s*(?:public|protected|private)\b|\Z)', body, re.M | re.S):
            signals += [n for r, n in re.findall(r'(Q_REVISION\(\d+\)\s*)?void\s+(\w+)\s*\(', s[1]) if not r]
        old = classes.get(h[1])
        if not old or len(props) > len(old[1]):
            classes[h[1]] = (h[2], props, signals)
types = {}
for f in top.glob('src/**/*.cpp'):
    for c, major, minor, name in re.findall(r'qmlRegister(?:Uncreatable)?Type<(\w+)>\s*\(\s*(?:"QtQuick"|uri)\s*,\s*(\d|major|versionMajor)\s*,\s*(\d|minor|versionMinor)\s*,\s*"(\w+)"', f.read_text(errors='replace')):
        if (major, minor) not in (('2', '0'), ('major', 'minor'), ('versionMajor', 'versionMinor')):
            continue
        props, signals, at = {'objectName'}, set(), c       # every QObject has it
        while at in classes:
            props |= set(classes[at][1]); signals |= set(classes[at][2]); at = classes[at][0]
        types[name] = {'properties': sorted(props), 'signals': sorted(signals)}
out = Path(__file__).resolve().parent.parent/'tests/qt51.json'
out.write_text('{\n'+',\n'.join(f'"{n}": {json.dumps(types[n])}' for n in sorted(types))+'\n}\n')
print(len(types), 'types')
