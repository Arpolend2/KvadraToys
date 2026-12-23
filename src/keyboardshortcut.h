#pragma once

#include "inputgrabber.h"
#include "shortcutdetector.h"

#include <QObject>
#include <QTimer>
#include <functional>
#include <memory>
#include <set>

class QSocketNotifier;

class KeyboardShortcut : public QObject {
public:
    KeyboardShortcut(InputGrabber &grabber, InputBackend &backend);
    ~KeyboardShortcut() override;

    bool start(std::string &error);
    void stop();
    bool running() const;
    void setTriggered(const std::function<void()> &callback);
    void setScreenshotTriggered(const std::function<void()> &callback);
    void setLongStartTriggered(const std::function<void()> &callback);
    void setSearchTriggered(const std::function<void()> &callback);
    void setError(const std::function<void(const std::string &)> &callback);

private:
    bool discardPending(std::string &error);
    void readAvailable();
    void fail(const std::string &error);

    InputGrabber &grabber_;
    InputBackend &backend_;
    std::unique_ptr<QSocketNotifier> notifier_;
    ShortcutDetector detector_;
    QTimer startHoldTimer_;
    bool startHeld_ = false;
    std::set<unsigned short> pressedKeys_;
    std::function<void()> triggered_;
    std::function<void()> screenshotTriggered_;
    std::function<void()> longStartTriggered_;
    std::function<void()> searchTriggered_;
    std::function<void(const std::string &)> error_;
    int fd_ = -1;
    bool ownsFd_ = false;
    unsigned long generation_ = 0;
};
