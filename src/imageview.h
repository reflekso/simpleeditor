#ifndef IMAGEVIEW_H
#define IMAGEVIEW_H

#include <QColor>
#include <QGraphicsView>
#include <QImage>

class QGraphicsPixmapItem;
class QGraphicsScene;
class QPainter;

// Simple image preview page: fit-to-window by default, Ctrl+wheel to zoom,
// double-click to toggle fit / 100%, drag to pan when zoomed.
class ImageView : public QGraphicsView {
    Q_OBJECT

public:
    explicit ImageView(QWidget *parent = nullptr);

    bool loadImage(const QString &path, QString *error = nullptr);
    void clear();
    bool hasImage() const { return !m_image.isNull(); }
    QSize imageSize() const { return m_image.size(); }
    qreal zoom() const { return m_zoom; }

    void setBackgroundColor(const QColor &color);
    void fitToWindow();
    void resetZoom();

protected:
    void resizeEvent(QResizeEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;
    void mouseDoubleClickEvent(QMouseEvent *event) override;
    void drawForeground(QPainter *painter, const QRectF &rect) override;

private:
    void applyZoom(qreal zoom);

    QGraphicsScene *m_scene = nullptr;
    QGraphicsPixmapItem *m_item = nullptr;
    QImage m_image;
    QColor m_outlineColor{255, 255, 255, 26};
    qreal m_zoom = 1.0;
    bool m_fit = true;
};

#endif // IMAGEVIEW_H