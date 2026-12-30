"""Do our screens only use what the radio's Qt 5.1 has? One unknown property, and it loads nothing at all, while the
newer Qt of this computer does not mind (1.0.14: MultiPointTouchArea.mouseEnabled, which came with 5.3).
qt51.json is from tools/qt51.py."""
import json, re, sys
from pathlib import Path

root = Path(__file__).resolve().parent.parent
types = json.loads((root/'tests/qt51.json').read_text())


def check(text):
    # Comments and what stands in quotes go, the lines stay
    text = re.sub(r'"(?:\\.|[^"\\\n])*"|//[^\n]*|/\*.*?\*/', lambda m: '""' if m[0][0] == '"' else '\n'*m[0].count('\n'), text, flags=re.S)
    bad, at, declared = [], 0, set(re.findall(r'\bproperty\s+\w+\s+(\w+)', text)) | set(re.findall(r'\bsignal\s+(\w+)', text))
    line = lambda: text.count('\n', 0, at)+1

    def space():
        nonlocal at
        while at < len(text) and (text[at].isspace() or text[at] == ';'):
            at += 1

    def value():                                         # to the end of an expression or a block
        nonlocal at
        depth = 0
        while at < len(text):
            c = text[at]
            if c in '([{':
                depth += 1
            elif c in ')]}':
                if not depth:
                    return
                depth -= 1
            elif c == ';' and not depth:
                return
            elif c == '\n' and not depth:
                before, after = text[:at].rstrip(), text[at:].lstrip()
                if before[-1] not in ':?+-*/%&|=<>,!' and after[:1] not in tuple('?:+*/%&|=<>,.'):
                    return
            at += 1

    def item(name):
        nonlocal at
        has = types.get(name)
        if has is None:
            bad.append(f'line {line()}: Qt 5.1 has no {name}')
            has = {'properties': [], 'signals': []}
        while True:
            space()
            if at >= len(text):
                sys.exit(f'{name}: no end')
            if text[at] == '}':
                at += 1
                return
            if m := re.compile(r'function\s+\w+\s*\([^)]*\)\s*').match(text, at):
                at = m.end(); value(); continue
            if m := re.compile(r'signal\s+\w+\s*(?:\([^)]*\))?').match(text, at):
                at = m.end(); continue
            if m := re.compile(r'(?:default\s+)?property\s+[\w<>]+\s+\w+\s*(:?)').match(text, at):
                at = m.end()
                if m[1]:
                    value()
                continue
            if m := re.compile(r'([A-Z]\w*)\s*\{').match(text, at):
                at = m.end(); item(m[1]); continue
            m = re.compile(r'([a-zA-Z]\w*)((?:\.\w+)*)\s*:').match(text, at)
            if not m:
                sys.exit(f'line {line()}: not understood: {text[at:at+50]!r}')
            what = m[1]
            if re.match(r'on[A-Z]', what):
                signal = what[2].lower()+what[3:]
                of = signal[:-7] if signal.endswith('Changed') else None
                good = signal in has['signals'] or signal in declared or of in has['properties'] or of in declared
            else:
                good = what == 'id' or what in has['properties'] or what in declared
            if not good:
                bad.append(f'line {line()}: {name} has no {what} in Qt 5.1')
            at = m.end(); value()

    first = re.compile(r'\s*import QtQuick 2\.0\s*([A-Z]\w*)\s*\{').match(text)
    if not first:
        return ['it does not begin with import QtQuick 2.0 alone']
    at = first.end()
    item(first[1])
    if m := re.search(r'\b(?:let|const)\s+\w|=>|`', text):
        bad.append(f'JavaScript newer than ES5: {m[0]}')
    return bad


# It must find what went wrong in 1.0.14, and other things of the kind
base = 'import QtQuick 2.0\nItem {\n%s\n}\n'
assert check(base % 'MultiPointTouchArea { id: a; anchors.fill: parent; mouseEnabled: true }') == ['line 3: MultiPointTouchArea has no mouseEnabled in Qt 5.1']
assert not check(base % 'property int n: 1\nonNChanged: n=0\nMultiPointTouchArea { maximumTouchPoints: 9; onCanceled: { var a={b:1} } }')
assert check(base % 'MouseArea { onTapped: 1 }') and check(base % 'TapHandler { }') and check(base % 'Text { text: a ?\n 1 :\n 2\n padding: 3 }')
wrong = 0
types['TripPanel'] = dict(types['Item'], properties=types['Item']['properties'] + ['host', 'stripHeight'])
for name in ('main.qml', 'problem.qml', 'TripPanel.qml'):
    for said in check((root/'qml'/name).read_text(encoding='utf-8')):
        print(f'{name}, {said}'); wrong = 1
# The one for the worst case has to load
from PySide6.QtCore import QUrl
from PySide6.QtGui import QGuiApplication
from PySide6.QtQml import QQmlComponent, QQmlEngine
app = QGuiApplication(['qml51', '-platform', 'offscreen'])
engine = QQmlEngine()
part = QQmlComponent(engine, QUrl.fromLocalFile(str(root/'qml/problem.qml')))
assert part.create(), part.errorString()
# Fingers as Qt tells of them: two get through, a third does not, and none stays down
from PySide6.QtCore import QMetaObject, QObject, Q_ARG, Qt
part = QQmlComponent(engine, QUrl.fromLocalFile(str(root/'qml/main.qml')))
main = part.create()
assert main, part.errorString()
seen = []
main.probe.connect(lambda v: seen.append((v >> 23 & 1, v >> 20 & 3)))
area = main.findChild(QObject, 'fingers')
def tell(bits, *ids):
    seen.clear()
    QMetaObject.invokeMethod(area, 'tell', Qt.DirectConnection, Q_ARG('QVariant', [{'pointId': i, 'x': 5, 'y': 5} for i in ids]), Q_ARG('QVariant', bits))
    return list(seen)
assert tell(1, 71) == [(0, 1)] and tell(1, 72, 73) == [(1, 1)] and tell(3, 71, 72, 73) == [(0, 3), (1, 3)]
assert tell(0, 73) == [] and tell(0, 71) == [(0, 0)] and tell(3, 72) == [(1, 3)] and tell(1, 74) == [(0, 1)] and tell(0, 72, 74) == [(1, 0), (0, 0)]
if wrong:
    sys.exit(1)
print('OK', flush=True)
import os
os._exit(0)
