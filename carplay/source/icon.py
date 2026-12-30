"""Generate the launcher icons and the static device illustration for Qt Quick 2.0."""
from pathlib import Path
from PySide6.QtCore import QBuffer, QIODevice, QPointF, QRectF, Qt
from PySide6.QtGui import QColor, QImage, QLinearGradient, QPainter, QPainterPath, QPen


def gradient(x, y, w, h, *colors):
    brush = QLinearGradient(x, y, x+w, y+h)
    for i, color in enumerate(colors):
        brush.setColorAt(i/(len(colors)-1), QColor(color))
    return brush


def rounded(p, x, y, w, h, radius, brush):
    p.setBrush(QColor(brush) if isinstance(brush, str) else brush)
    p.drawRoundedRect(QRectF(x, y, w, h), radius, radius)


def wallpaper(p, x, y, w, h, radius):
    p.save()
    frame = QPainterPath()
    frame.addRoundedRect(QRectF(x, y, w, h), radius, radius)
    p.setClipPath(frame)
    p.translate(x, y)
    p.scale(w/100, h/100)
    p.fillRect(QRectF(0, 0, 100, 100), gradient(0, 0, 45, 80, '#11268c', '#374fff', '#9d77ff'))
    for start, curve, colors in [
        (46, (45, 100, 52, -15, 110, 8), ('#765aff', '#51eafa', '#167af9')),
        (30, (42, 24, 58, 110, 110, 55), ('#82faff', '#1683ff', '#2333bc')),
        (93, (38, 104, 57, 48, 110, 41), ('#151889', '#3c44f0', '#ce90ff')),
        (65, (48, 63, 58, 108, 110, 73), ('#0748db', '#12209e', '#601fce')),
    ]:
        path = QPainterPath(QPointF(-5, start))
        path.cubicTo(*curve)
        path.lineTo(110, 105)
        path.lineTo(-5, 105)
        p.fillPath(path, gradient(0, start, 100, 0, *colors))
    p.restore()


def arrow(p, x, y, scale):
    p.save()
    p.translate(x, y)
    p.scale(scale, scale)
    p.rotate(28)
    path = QPainterPath(QPointF(0, -31))
    path.lineTo(23, 24)
    path.lineTo(0, 13)
    path.lineTo(-23, 24)
    path.closeSubpath()
    p.setPen(QPen(QColor('white'), 4, Qt.PenStyle.SolidLine, Qt.PenCapStyle.RoundCap, Qt.PenJoinStyle.RoundJoin))
    p.setBrush(QColor('white'))
    p.drawPath(path)
    p.restore()


def canvas(w, h):
    image = QImage(w, h, QImage.Format.Format_ARGB32_Premultiplied)
    image.fill(0)
    p = QPainter(image)
    p.setRenderHint(QPainter.RenderHint.Antialiasing)
    p.setPen(Qt.PenStyle.NoPen)
    return image, p


def badge(p, radius):
    rounded(p,0,0,100,100,radius,gradient(0,0,85,90,'#13344a','#091624','#0b4253'))
    p.setBrush(Qt.BrushStyle.NoBrush)
    p.setPen(QPen(QColor('#55eed7'),7,Qt.PenStyle.SolidLine,Qt.PenCapStyle.RoundCap))
    p.drawArc(QRectF(15,17,70,70),-26*16,232*16)
    p.setPen(Qt.PenStyle.NoPen)
    arrow(p,50,53,0.82)
    rounded(p,32,83,36,5,2.5,'#75ecff')


def car():
    # For the iPhone's screen, which rounds the corners itself.
    image, p = canvas(720, 720)
    p.scale(7.2, 7.2)
    badge(p, 0)
    p.end()
    return image.scaled(120, 120, Qt.AspectRatioMode.IgnoreAspectRatio, Qt.TransformationMode.SmoothTransformation)


def draw(size):
    # The head unit expects 120 visible pixels in a 176 pixel tile.
    image, p = canvas(1056, 1056)
    p.translate(168, 168)
    p.scale(7.2, 7.2)
    badge(p, 24)
    p.end()
    return image.scaled(size, size, Qt.AspectRatioMode.IgnoreAspectRatio, Qt.TransformationMode.SmoothTransformation)


def devices():
    image, p = canvas(1680, 1040)
    p.scale(4, 4)
    for x, y, w, h, r in [(4, 6, 364, 226, 31), (298, 48, 115, 208, 26)]:
        rounded(p, x, y, w, h, r, gradient(x, y, w, h, '#aabad5', '#343749', '#777f96', '#30364b'))
        rounded(p, x+2, y+2, w-4, h-4, r-2, '#0b0c12')
        wallpaper(p, x+9, y+9, w-18, h-18, r-9)
    arrow(p, 166, 119, 1.65)
    rounded(p, 335, 62, 41, 11, 6, '#050508')
    rounded(p, 334, 238, 43, 3, 1.5, 'white')
    p.end()
    return image.scaled(420, 260, Qt.AspectRatioMode.IgnoreAspectRatio, Qt.TransformationMode.SmoothTransformation)


if __name__ == '__main__':
    folder = Path(__file__).resolve().parent/'qml'
    for name, image in [('logo', draw(106)), ('devices', devices())]:
        if not image.save(str(folder/(name+'.png'))):
            raise RuntimeError(name)
    buffer = QBuffer()
    buffer.open(QIODevice.OpenModeFlag.WriteOnly)
    if not car().save(buffer, 'PNG'):
        raise RuntimeError('car')
    data = buffer.data().data()
    lines = [','.join(map(str, data[i:i+32]))+',' for i in range(0, len(data), 32)]
    (folder.parent/'src/icon.h').write_text('#pragma once\n// The app\'s icon for the iPhone\'s screen, 120 x 120, a PNG. Made by icon.py.\n'
                                            'static const unsigned char CarIcon[]={\n'+'\n'.join(lines)+'\n};\n')
