"""Small raster icons for Qt 5.1, drawn at build time."""
from pathlib import Path
from PySide6.QtCore import QPointF, Qt
from PySide6.QtGui import QImage, QPainter, QPainterPath, QColor, QPen

def draw(folder):
    for name,color,strokes in [
        ('fuel','#FFBD44',[
            [(2,21),(15,21)],[(4,21),(4,3),(13,3),(13,21)],[(4,11),(13,11)],
            [(13,13),(16,13),(16,18),(16,21,21,21,21,18),(21,8),(17,4)],[(18,5),(18,9),(21,10)]]),
        ('clock','#51DFFF',[
            [(12,2),(17.52,2,22,6.48,22,12),(22,17.52,17.52,22,12,22),
             (6.48,22,2,17.52,2,12),(2,6.48,6.48,2,12,2)],[(12,6),(12,12),(16,15)]]),
        ('road','#78EFAD',[
            [(3,21),(8,3)],[(21,21),(16,3)],[(12,4),(12,6)],[(12,10),(12,13)],[(12,17),(12,21)]]),
        ('power','#51DFFF',[[(14,2),(4,14),(11,14),(9,22),(20,9),(13,9),(14,2)]]),
        ('regen','#78EFAD',[
            [(3,11),(4,2,15,0,20,8)],[(20,3),(20,8),(15,8)],
            [(21,13),(20,22,9,24,4,16)],[(4,21),(4,16),(9,16)]])
    ]:
        img=QImage(56,56,QImage.Format_ARGB32_Premultiplied)
        img.fill(Qt.transparent)
        p=QPainter(img)
        p.setRenderHint(QPainter.Antialiasing)
        p.scale(56/24,56/24)
        p.setPen(QPen(QColor(color),1.75,Qt.SolidLine,Qt.RoundCap,Qt.RoundJoin))
        for start,*segments in strokes:
            path=QPainterPath(QPointF(*start))
            for segment in segments:
                (path.lineTo if len(segment)==2 else path.cubicTo)(*segment)
            p.drawPath(path)
        p.end()
        if not img.save(str(folder/(name+'.png'))): raise RuntimeError(name)

if __name__=='__main__': draw(Path(__file__).parent/'qml')
