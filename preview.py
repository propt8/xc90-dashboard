"""Desktop preview of the same QML as the Sensus app. Requires PySide6-Essentials."""
from pathlib import Path
from PySide6.QtCore import QUrl
from PySide6.QtGui import QGuiApplication
from PySide6.QtQuick import QQuickView

app = QGuiApplication([])
view = QQuickView()
view.setTitle("XC90 Dashboard   ·   Peržiūra")
view.setResizeMode(QQuickView.SizeRootObjectToView)
view.setSource(QUrl.fromLocalFile(str(Path(__file__).resolve().parent/'src/qml/main.qml')))
root = view.rootObject()
if not root:
    raise SystemExit(str(view.errors()))

def resize():
    root.setProperty("placeWidth",view.width())
    root.setProperty("placeHeight",view.height())

root.setProperty("full",1)
view.widthChanged.connect(resize)
view.heightChanged.connect(resize)
h = min(856,app.primaryScreen().availableGeometry().height()-110)
view.resize(round(h*748/856),h)
resize()
view.show()
app.exec()
