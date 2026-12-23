#include "../src/frameconversion.h"

#include <cassert>

int main()
{
    using Aurora::StreamCamera::YCbCrFrame;
    const uint8_t y[] = {16, 235, 16, 16, 235, 16, 235, 16};
    const uint8_t cb[] = {128, 128, 128, 128};
    const uint8_t cr[] = {128, 128, 128, 128};
    YCbCrFrame frame = {y, cb, cr, 4, 2, 1, 3, 2, 0};
    QImage image = screenshotFromYCbCr(frame);
    assert(image.width() == 3 && image.height() == 2);
    assert(image.pixel(0, 0) == qRgb(0, 0, 0));
    assert(image.pixel(1, 0) == qRgb(255, 255, 255));
    assert(image.pixel(0, 1) == qRgb(255, 255, 255));
    frame.yStride = 2;
    assert(screenshotFromYCbCr(frame).isNull());
    frame.yStride = 4;
    frame.cb = nullptr;
    assert(screenshotFromYCbCr(frame).isNull());
}
