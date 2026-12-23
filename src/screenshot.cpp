#include "screenshot.h"
#include "frameconversion.h"

#include <QDateTime>
#include <QCoreApplication>
#include <QDebug>
#include <QDir>
#include <QEvent>
#include <QFile>
#include <QImage>
#include <QSaveFile>
#include <QStandardPaths>
#include <QTransform>

#include <algorithm>
#include <cstdint>
#include <vector>

namespace {
const QEvent::Type screenshotResultType =
        static_cast<QEvent::Type>(QEvent::registerEventType());

class ScreenshotResultEvent : public QEvent {
public:
    ScreenshotResultEvent(unsigned long generation, const QImage &image, const QString &error)
        : QEvent(screenshotResultType), generation(generation), image(image), error(error) {}

    unsigned long generation;
    QImage image;
    QString error;
};
}

Screenshot::Screenshot(QObject *parent) : QObject(parent)
{
    timeout_.setSingleShot(true);
    connect(&timeout_, &QTimer::timeout, this, [this]() {
        finish(QImage(), QStringLiteral("Не удалось получить снимок экрана вовремя."));
    });
}

Screenshot::~Screenshot() { closeCamera(); }

void Screenshot::setResultHandler(const std::function<void(const QString &, bool)> &handler)
{
    result_ = handler;
}

void Screenshot::capture()
{
    using namespace Aurora::StreamCamera;
    if (camera_) {
        if (result_)
            result_(QStringLiteral("Снимок экрана уже создаётся."), false);
        return;
    }
    CameraManager *manager = StreamCameraManager();
    CameraInfo screen;
    bool found = false;
    if (manager) {
        for (int i = 0; i < manager->getNumberOfCameras(); ++i) {
            CameraInfo candidate;
            if (manager->getCameraInfo(i, candidate) && candidate.facing == CameraFacing::Screen) {
                screen = candidate;
                found = true;
                break;
            }
        }
    }
    std::vector<CameraCapability> capabilities;
    if (!found || !manager->queryCapabilities(screen.id, capabilities) || capabilities.empty()) {
        if (result_)
            result_(QStringLiteral("Захват экрана недоступен. Проверьте разрешение ScreenCapture."), false);
        return;
    }
    capabilities.erase(std::remove_if(capabilities.begin(), capabilities.end(),
                                     [](const CameraCapability &cap) {
        return !cap.width || !cap.height || !cap.fps;
    }), capabilities.end());
    if (capabilities.empty()) {
        if (result_)
            result_(QStringLiteral("Нет подходящего формата снимка экрана."), false);
        return;
    }
    const auto selected = std::max_element(capabilities.begin(), capabilities.end(),
                                           [](const CameraCapability &a, const CameraCapability &b) {
        const uint64_t areaA = uint64_t(a.width) * a.height;
        const uint64_t areaB = uint64_t(b.width) * b.height;
        return areaA == areaB ? a.fps > b.fps : areaA < areaB;
    });
    camera_ = manager->openCamera(screen.id);
    if (!camera_) {
        if (result_)
            result_(QStringLiteral("Не удалось открыть источник снимка экрана."), false);
        return;
    }
    ++generation_;
    claimed_ = false;
    camera_->setListener(this);
    if (!camera_->startCapture(*selected)) {
        finish(QImage(), QStringLiteral("Не удалось начать захват экрана."));
        return;
    }
    timeout_.start(10000);
}

void Screenshot::onCameraFrame(std::shared_ptr<Aurora::StreamCamera::GraphicBuffer> buffer)
{
    if (claimed_.exchange(true))
        return;
    const unsigned long generation = generation_.load();
    QImage image;
    if (buffer) {
        const auto frame = buffer->mapYCbCr();
        if (frame)
            image = screenshotFromYCbCr(*frame);
        if (!image.isNull() && buffer->rotation() % 360)
            image = image.transformed(QTransform().rotate(buffer->rotation() % 360));
    }
    QCoreApplication::postEvent(this, new ScreenshotResultEvent(
                generation, image, image.isNull()
                ? QStringLiteral("Не удалось прочитать кадр экрана.") : QString()));
}

void Screenshot::onCameraError(const std::string &error)
{
    if (claimed_.exchange(true))
        return;
    const unsigned long generation = generation_.load();
    const QString message = QStringLiteral("Ошибка захвата экрана: ") + QString::fromStdString(error);
    QCoreApplication::postEvent(this, new ScreenshotResultEvent(generation, QImage(), message));
}

void Screenshot::onCameraParameterChanged(Aurora::StreamCamera::CameraParameter, const std::string &) {}

bool Screenshot::event(QEvent *event)
{
    if (event->type() != screenshotResultType)
        return QObject::event(event);
    auto *result = static_cast<ScreenshotResultEvent *>(event);
    if (result->generation == generation_.load())
        finish(result->image, result->error);
    return true;
}

void Screenshot::closeCamera()
{
    timeout_.stop();
    ++generation_;
    if (camera_) {
        camera_->setListener(nullptr);
        if (!camera_->stopCapture())
            qWarning() << "Не удалось остановить захват экрана";
        camera_.reset();
    }
}

void Screenshot::finish(const QImage &image, const QString &error)
{
    closeCamera();
    if (!error.isEmpty()) {
        if (result_)
            result_(error, false);
        return;
    }
    const QString pictures = QStandardPaths::writableLocation(QStandardPaths::PicturesLocation);
    QDir directory(pictures);
    if (pictures.isEmpty() || !directory.mkpath(QStringLiteral("Screenshots")) ||
        !directory.cd(QStringLiteral("Screenshots"))) {
        if (result_)
            result_(QStringLiteral("Не удалось открыть папку снимков."), false);
        return;
    }
    const QString base = QStringLiteral("Screenshot-") + QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss-zzz"));
    QString path = directory.filePath(base + QStringLiteral(".png"));
    for (int n = 1; QFile::exists(path); ++n)
        path = directory.filePath(base + QStringLiteral("-") + QString::number(n) + QStringLiteral(".png"));
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || !image.save(&file, "PNG") || !file.commit()) {
        if (result_)
            result_(QStringLiteral("Не удалось сохранить снимок экрана: ") + file.errorString(), false);
        return;
    }
    if (result_)
        result_(path, true);
}
