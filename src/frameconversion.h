#pragma once

#include <QImage>
#include <streamcamera/streamcamera-common.h>

QImage screenshotFromYCbCr(const Aurora::StreamCamera::YCbCrFrame &frame);
