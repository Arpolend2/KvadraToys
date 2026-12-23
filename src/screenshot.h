#pragma once

#include <QObject>
#include <QTimer>
#include <streamcamera/streamcamera.h>

#include <atomic>
#include <functional>
#include <memory>

class QImage;
class QEvent;

class Screenshot : public QObject, private Aurora::StreamCamera::CameraListener {
public:
    explicit Screenshot(QObject *parent = nullptr);
    ~Screenshot() override;
    void capture();
    void setResultHandler(const std::function<void(const QString &, bool)> &handler);

private:
    bool event(QEvent *event) override;
    void onCameraFrame(std::shared_ptr<Aurora::StreamCamera::GraphicBuffer> buffer) override;
    void onCameraError(const std::string &error) override;
    void onCameraParameterChanged(Aurora::StreamCamera::CameraParameter, const std::string &) override;
    void finish(const QImage &image, const QString &error);
    void closeCamera();

    std::shared_ptr<Aurora::StreamCamera::Camera> camera_;
    std::function<void(const QString &, bool)> result_;
    QTimer timeout_;
    std::atomic<bool> claimed_{false};
    std::atomic<unsigned long> generation_{0};
};
