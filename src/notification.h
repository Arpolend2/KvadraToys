#pragma once

#include <QString>
#include <functional>

class QObject;

void notifyScreenshot(QObject *context, const std::function<void(const QString &)> &finished);
