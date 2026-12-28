#include "imageview.h"

#include <QGraphicsPixmapItem>
#include <QGraphicsScene>
#include <QImageReader>
#include <QMouseEvent>
#include <QPainter>
#include <QPen>
#include <QResizeEvent>
#include <QTransform>
#include <QWheelEvent>
#include <QtMath>

namespace {
constexpr qreal kImageMargin = 22.0;
constexpr qreal kMinZoom = 0.05;
constexpr qreal kMaxZoom = 8.0;
} // namespace

ImageView::ImageView(QWidget *parent) : QGraphicsView(parent) {
    setObjectName("imageView");
    setFrameShape(QFrame::NoFrame);
    setAlignment(Qt::AlignCenter);
    setRenderHint(QPainter::SmoothPixmapTransform, true);
    setTransformationAnchor(QGraphicsView::AnchorUnderMouse);
    setResizeAnchor(QGraphicsView::AnchorViewCenter);
    setDragMode(QGraphicsView::ScrollHandDrag);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);

    m_scene = new QGraphicsScene(this);
    setScene(m_scene);
    m_item = m_scene->addPixmap(QPixmap());
    m_item->setTransformationMode(Qt::SmoothTransformation);
    m_scene->setSceneRect(m_item->boundingRect());
    setBackgroundColor(QColor("#1e1e2e"));
}

bool ImageView::loadImage(const QString &path, QString *error) {
    QImageReader reader(path);
    reader.setAutoTransform(true);
    if (!reader.canRead()) {
        if (error)
            *error = "Cannot read image: " + path;
        return false;
    }
    // Avoid decoding absurdly large images at full resolution immediately;
    // the preview is fit-to-window and can still zoom within this limit.
    const QSize natural = reader.size();
    constexpr int kMaxDecodeSide = 8192;
    if (natural.isValid() && natural.width() > 0 && natural.height() > 0 &&
        qMax(natural.width(), natural.height()) > kMaxDecodeSide) {
        const qreal scale = qreal(kMaxDecodeSide) /
                            qMax(natural.width(), natural.height());
        reader.setScaledSize(QSize(qMax(1, qRound(natural.width() * scale)),
                                   qMax(1, qRound(natural.height() * scale))));
    }
    const QImage image = reader.read();
    if (image.isNull()) {
        if (error)
            *error = "Cannot load image: " + reader.errorString();
        return false;
    }

    m_image = image;
    m_item->setPixmap(QPixmap::fromImage(m_image));
    m_scene->setSceneRect(m_item->boundingRect());
    m_fit = true;
    fitToWindow();
    return true;
}

void ImageView::clear() {
    m_image = QImage();
    m_item->setPixmap(QPixmap());
    m_scene->setSceneRect(QRectF());
    m_zoom = 1.0;
    m_fit = true;
    resetTransform();
}

void ImageView::setBackgroundColor(const QColor &color) {
    if (!color.isValid())
        return;
    setBackgroundBrush(color);
    // A pure black or white 10% outline keeps content images from bleeding
    // into the background without tinting their edges.
    m_outlineColor = color.lightness() < 128 ? QColor(255, 255, 255, 26)
                                             : QColor(0, 0, 0, 26);
    viewport()->update();
}

void ImageView::drawForeground(QPainter *painter, const QRectF &rect) {
    QGraphicsView::drawForeground(painter, rect);
    if (m_image.isNull() || !m_item)
        return;

    const QRect viewRect = mapFromScene(m_item->sceneBoundingRect()).boundingRect();
    if (!viewRect.intersects(viewport()->rect()))
        return;

    painter->save();
    painter->setTransform(QTransform());
    QPen pen(m_outlineColor, 1);
    pen.setCosmetic(true);
    painter->setPen(pen);
    painter->setBrush(Qt::NoBrush);
    // 1px outline inset by 1px, so it never changes the image's size.
    painter->drawRect(QRectF(viewRect).adjusted(0.5, 0.5, -0.5, -0.5));
    painter->restore();
}

void ImageView::fitToWindow() {
    if (m_image.isNull()) {
        resetTransform();
        return;
    }
    const qreal availW = qMax<qreal>(40.0, viewport()->width() - 2 * kImageMargin);
    const qreal availH = qMax<qreal>(40.0, viewport()->height() - 2 * kImageMargin);
    const qreal scale =
        qMin<qreal>(1.0, qMin(availW / m_image.width(), availH / m_image.height()));
    applyZoom(scale);
    m_fit = true;
    centerOn(m_item);
}

void ImageView::resetZoom() {
    applyZoom(1.0);
    m_fit = false;
    centerOn(m_item);
}

void ImageView::applyZoom(qreal zoom) {
    m_zoom = qBound(kMinZoom, zoom, kMaxZoom);
    resetTransform();
    scale(m_zoom, m_zoom);
}

void ImageView::resizeEvent(QResizeEvent *event) {
    QGraphicsView::resizeEvent(event);
    if (m_fit && !m_image.isNull())
        fitToWindow();
}

void ImageView::wheelEvent(QWheelEvent *event) {
    if (!m_image.isNull() && (event->modifiers() & Qt::ControlModifier)) {
        const int delta = event->angleDelta().y();
        if (delta != 0) {
            const qreal factor = qPow(1.15, delta / 120.0);
            m_fit = false;
            applyZoom(m_zoom * factor);
            event->accept();
            return;
        }
    }
    QGraphicsView::wheelEvent(event);
}

void ImageView::mouseDoubleClickEvent(QMouseEvent *event) {
    if (event->button() == Qt::LeftButton && !m_image.isNull()) {
        if (m_fit)
            resetZoom();
        else
            fitToWindow();
        event->accept();
        return;
    }
    QGraphicsView::mouseDoubleClickEvent(event);
}