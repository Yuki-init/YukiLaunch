#pragma once
// image://tint/<colour>/<url>: an image multiplied by a colour (ES-DE's color property), done once while the image
// is decoded, at the requested size. Works with every Qt Quick renderer, GL ES 2 and software alike.
#include <QQuickImageProvider>

class TintProvider : public QQuickImageProvider
{
public:
    TintProvider() : QQuickImageProvider(QQuickImageProvider::Image, QQuickImageProvider::ForceAsynchronousImageLoading) {}
    QImage requestImage(const QString &id, QSize *size, const QSize &requestedSize) override;
};
