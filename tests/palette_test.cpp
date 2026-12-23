#include "coverprovider.h"
#include "palette.h"

#include <QBuffer>
#include <QImage>
#include <QPainter>
#include <QTest>

using namespace legato;

class PaletteTest : public QObject
{
    Q_OBJECT

private slots:
    void findsTheMainHues()
    {
        // Mostly red with a blue band: red first, blue second.
        QImage image(100, 100, QImage::Format_RGB32);
        image.fill(QColor(220, 30, 40));
        QPainter(&image).fillRect(0, 0, 100, 30, QColor(30, 60, 220));
        const QList<QColor> colors = extractPalette(image);
        QCOMPARE(colors.size(), 3);
        QVERIFY(colors[0].red() > 180 && colors[0].blue() < 80);
        QVERIFY(colors[1].blue() > 180 && colors[1].red() < 80);
    }

    void greyCoversGiveANeutralPalette()
    {
        QImage image(64, 64, QImage::Format_RGB32);
        image.fill(QColor(128, 128, 128));
        const QList<QColor> colors = extractPalette(image);
        QCOMPARE(colors.size(), 3);
        QCOMPARE(colors[0].hsvSaturation(), 0);
    }

    void accentKeepsContrast()
    {
        // A near-white cover still gives an accent visible on the light background, and the
        // near-black one on the dark background.
        QVERIFY(accentFrom(QColor(250, 245, 230), false).lightnessF() <= 0.52f);
        QVERIFY(accentFrom(QColor(20, 10, 40), true).lightnessF() >= 0.62f);
        // Every hue reads as text on both backgrounds. Yellow and cyan at the lightness that suits
        // blue were nearly invisible on the light one.
        const QColor light(0xfa, 0xfa, 0xfa);
        const QColor dark(0x10, 0x10, 0x10);
        for (int hue = 0; hue < 360; hue += 15) {
            const QColor cover = QColor::fromHsl(hue, 230, 140);
            QVERIFY2(contrast(accentFrom(cover, false), light) >= 4.5, qPrintable(QString::number(hue)));
            QVERIFY2(contrast(accentFrom(cover, true), dark) >= 4.5, qPrintable(QString::number(hue)));
        }
        // The hue stays: a yellow cover gives a dark yellow, not a grey.
        QCOMPARE(accentFrom(QColor(240, 220, 20), false).hslHue() / 10, QColor(240, 220, 20).hslHue() / 10);
        QCOMPARE(qRound(contrast(Qt::black, Qt::white)), 21);
    }

    void decodeCropsTheCenter()
    {
        // A wide image: left third red, middle green, right third blue.
        QImage wide(300, 100, QImage::Format_RGB32);
        QPainter painter(&wide);
        painter.fillRect(0, 0, 100, 100, Qt::red);
        painter.fillRect(100, 0, 100, 100, Qt::green);
        painter.fillRect(200, 0, 100, 100, Qt::blue);
        painter.end();
        QByteArray png;
        QBuffer buffer(&png);
        buffer.open(QIODevice::WriteOnly);
        wide.save(&buffer, "PNG");

        const QImage square = CoverProvider::decode(png, QSize(50, 50));
        QCOMPARE(square.size(), QSize(50, 50));
        QCOMPARE(QColor(square.pixel(25, 25)), QColor(Qt::green));
        QVERIFY(CoverProvider::decode("not an image", QSize(50, 50)).isNull());
    }

    void blurSoftensSharpEdge()
    {
        QImage split(64, 64, QImage::Format_RGB32);
        QPainter painter(&split);
        painter.fillRect(0, 0, 32, 64, Qt::red);
        painter.fillRect(32, 0, 32, 64, Qt::blue);
        painter.end();

        const QImage blurred = CoverProvider::blur(split, 6);
        QCOMPARE(blurred.size(), split.size());
        const QColor leftEdge(blurred.pixel(31, 32));
        const QColor rightEdge(blurred.pixel(32, 32));
        // The hard red/blue step melts smoothly across the seam.
        QVERIFY(leftEdge.blue() > 40 && leftEdge.red() > 40);
        QVERIFY(rightEdge.blue() > 40 && rightEdge.red() > 40);
        // Far corners stay faithful to their side.
        QVERIFY(QColor(blurred.pixel(2, 32)).red() > 220);
        QVERIFY(QColor(blurred.pixel(61, 32)).blue() > 220);
        QVERIFY(CoverProvider::blur(QImage()).isNull());
    }
};

QTEST_MAIN(PaletteTest)
#include "palette_test.moc"
