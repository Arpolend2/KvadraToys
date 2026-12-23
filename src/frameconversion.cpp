#include "frameconversion.h"

#include <algorithm>

QImage screenshotFromYCbCr(const Aurora::StreamCamera::YCbCrFrame &frame)
{
    if (!frame.y || !frame.cb || !frame.cr || !frame.width || !frame.height ||
        !frame.chromaStep || frame.yStride < frame.width ||
        frame.cStride < ((frame.width + 1) / 2 - 1) * frame.chromaStep + 1)
        return QImage();
    QImage image(frame.width, frame.height, QImage::Format_RGB32);
    if (image.isNull())
        return image;
    for (int y = 0; y < frame.height; ++y) {
        QRgb *row = reinterpret_cast<QRgb *>(image.scanLine(y));
        for (int x = 0; x < frame.width; ++x) {
            const int luma = std::max(0, int(frame.y[y * frame.yStride + x]) - 16);
            const int offset = (y / 2) * frame.cStride + (x / 2) * frame.chromaStep;
            const int cb = int(frame.cb[offset]) - 128;
            const int cr = int(frame.cr[offset]) - 128;
            row[x] = qRgb(qBound(0, (298 * luma + 409 * cr + 128) >> 8, 255),
                          qBound(0, (298 * luma - 100 * cb - 208 * cr + 128) >> 8, 255),
                          qBound(0, (298 * luma + 516 * cb + 128) >> 8, 255));
        }
    }
    return image;
}
