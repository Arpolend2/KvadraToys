#include "../src/screenshot.h"

#include <QCoreApplication>
#include <QEventLoop>
#include <QFileInfo>
#include <QImage>
#include <QTemporaryDir>

#include <cassert>
#include <thread>

using namespace Aurora::StreamCamera;

class TestBuffer : public GraphicBuffer {
public:
    explicit TestBuffer(uint16_t rotation) : rotation_(rotation) {}
    std::shared_ptr<const YCbCrFrame> mapYCbCr() override
    {
        static const uint8_t y[] = {16, 235, 16, 235};
        static const uint8_t chroma[] = {128};
        return std::make_shared<YCbCrFrame>(YCbCrFrame{y, chroma, chroma, 2, 1, 1, 2, 2, 0});
    }
    std::shared_ptr<const RawImageFrame> map() override { return {}; }
    std::shared_ptr<const Frame> mapFrame() override { return {}; }
    uint16_t rotation() const override { return rotation_; }
private:
    uint16_t rotation_;
};

class TestCamera : public Camera {
public:
    bool started = false;
    bool getInfo(CameraInfo &) override { return false; }
    std::vector<PixelFormat> getSupportedPixelFormats() override { return {}; }
    bool startCapture(const CameraCapability &, PixelFormat) override { started = true; return true; }
    bool stopCapture() override { started = false; return true; }
    bool captureStarted() const override { return started; }
    std::string getParameterRange(CameraParameter) override { return {}; }
    std::string getParameter(CameraParameter) override { return {}; }
    bool setParameter(CameraParameter, const std::string &) override { return false; }
    std::vector<PixelFormatDescription> getSupportedFormats() override { return {}; }
    bool isFormatSupported(const PixelFormatDescription &) override { return false; }
    bool isFormatSupported(PixelFormat) override { return false; }
    bool queryCapabilityRanges(PixelFormat, CameraCapabilityRanges &) override { return false; }
    bool findClosestCapability(PixelFormat, const CameraCapabilityEx &, CameraCapabilityEx &,
                               CameraCapabilityPriority) override { return false; }
    bool startCapture(const CameraCapabilityEx &, PixelFormat) override { return false; }
    bool queryCapabilities(std::vector<CameraCapability> &) override { return false; }
    void deliver(uint16_t rotation)
    {
        std::lock_guard<std::recursive_mutex> lock(m_cameraListenerMutex);
        assert(m_cameraListener);
        m_cameraListener->onCameraFrame(std::make_shared<TestBuffer>(rotation));
    }
};

class TestManager : public CameraManager {
public:
    std::shared_ptr<TestCamera> camera = std::make_shared<TestCamera>();
    bool init() override { return true; }
    int getNumberOfCameras() override { return 1; }
    bool getCameraInfo(unsigned int, CameraInfo &info) override
    {
        info.id = "screen";
        info.facing = CameraFacing::Screen;
        return true;
    }
    bool queryCapabilities(const std::string &, std::vector<CameraCapability> &caps) override
    {
        caps.push_back({2, 2, 1});
        return true;
    }
    std::shared_ptr<Camera> openCamera(const std::string &) override { return camera; }
    std::vector<PixelFormatDescription> getSupportedFormats(const std::string &) override { return {}; }
    bool queryCapabilityRanges(const std::string &, PixelFormat, CameraCapabilityRanges &) override { return false; }
    bool findClosestCapability(const std::string &, PixelFormat, const CameraCapabilityEx &,
                               CameraCapabilityEx &, CameraCapabilityPriority) override { return false; }
};

TestManager manager;

extern "C" CameraManager *StreamCameraManager() { return &manager; }

int main(int argc, char **argv)
{
    QTemporaryDir home;
    assert(home.isValid());
    qputenv("HOME", home.path().toUtf8());
    QCoreApplication app(argc, argv);
    Screenshot screenshot;
    const uint16_t rotations[] = {0, 90, 180, 270};
    const int expected[4][4] = {
        {0, 255, 0, 255},
        {0, 0, 255, 255},
        {255, 0, 255, 0},
        {255, 255, 0, 0}
    };
    for (int i = 0; i < 4; ++i) {
        QString path;
        bool success = false;
        QEventLoop loop;
        screenshot.setResultHandler([&](const QString &result, bool ok) {
            path = result;
            success = ok;
            loop.quit();
        });
        screenshot.capture();
        assert(manager.camera->started);
        std::thread worker([&]() { manager.camera->deliver(rotations[i]); });
        worker.join();
        QTimer::singleShot(2000, &loop, &QEventLoop::quit);
        loop.exec();
        assert(success && QFileInfo::exists(path));
        assert(!manager.camera->started);
        QImage image(path);
        assert(image.size() == QSize(2, 2));
        for (int y = 0; y < 2; ++y) {
            for (int x = 0; x < 2; ++x) {
                const int value = expected[i][y * 2 + x];
                assert(image.pixel(x, y) == qRgb(value, value, value));
            }
        }
    }
}
