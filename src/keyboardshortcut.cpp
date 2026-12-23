#include "keyboardshortcut.h"

#include <QSocketNotifier>
#include <QTimer>

#include <cerrno>
#include <cstring>
#include <linux/input.h>
#include <unistd.h>

namespace {
std::string readError()
{
    return std::string("Не удалось прочитать события клавиатуры: ") + std::strerror(errno);
}
}

KeyboardShortcut::KeyboardShortcut(InputGrabber &grabber, InputBackend &backend)
    : grabber_(grabber), backend_(backend)
{
    startHoldTimer_.setSingleShot(true);
    startHoldTimer_.setInterval(1000);
    connect(&startHoldTimer_, &QTimer::timeout, this, [this]() {
        if (startHeld_ && !grabber_.locked() && detector_.synchronized() && longStartTriggered_)
            longStartTriggered_();
    });
}

KeyboardShortcut::~KeyboardShortcut() { stop(); }

bool KeyboardShortcut::start(std::string &error)
{
    stop();
    error.clear();
    ownsFd_ = !grabber_.locked();
    fd_ = ownsFd_ ? grabber_.openKeyboard(error) : grabber_.keyboardFd();
    if (fd_ < 0)
        return false;
    if (!ownsFd_ && !discardPending(error)) {
        stop();
        return false;
    }

    notifier_.reset(new QSocketNotifier(fd_, QSocketNotifier::Read));
    connect(notifier_.get(), &QSocketNotifier::activated, this, [this](int) {
        readAvailable();
    });
    return true;
}

void KeyboardShortcut::stop()
{
    ++generation_;
    notifier_.reset();
    if (ownsFd_ && fd_ >= 0)
        backend_.closeDevice(fd_);
    fd_ = -1;
    ownsFd_ = false;
    startHoldTimer_.stop();
    startHeld_ = false;
    pressedKeys_.clear();
    detector_.reset();
}

bool KeyboardShortcut::running() const { return notifier_ != nullptr; }
void KeyboardShortcut::setTriggered(const std::function<void()> &callback) { triggered_ = callback; }
void KeyboardShortcut::setScreenshotTriggered(const std::function<void()> &callback) { screenshotTriggered_ = callback; }
void KeyboardShortcut::setLongStartTriggered(const std::function<void()> &callback) { longStartTriggered_ = callback; }
void KeyboardShortcut::setSearchTriggered(const std::function<void()> &callback) { searchTriggered_ = callback; }
void KeyboardShortcut::setError(const std::function<void(const std::string &)> &callback) { error_ = callback; }

bool KeyboardShortcut::discardPending(std::string &error)
{
    input_event events[32];
    for (int i = 0; i < 64; ++i) {
        const ssize_t count = ::read(fd_, events, sizeof(events));
        if (count > 0 && count % sizeof(input_event) == 0)
            continue;
        if (count < 0 && errno == EINTR) {
            --i;
            continue;
        }
        if (count < 0 && (errno == EAGAIN || errno == EWOULDBLOCK))
            return true;
        error = count < 0 ? readError() : "Поток событий клавиатуры недоступен.";
        return false;
    }
    error = "Не удалось очистить очередь событий клавиатуры.";
    return false;
}

void KeyboardShortcut::readAvailable()
{
    input_event events[32];
    for (;;) {
        const ssize_t count = ::read(fd_, events, sizeof(events));
        if (count < 0 && errno == EINTR)
            continue;
        if (count < 0 && (errno == EAGAIN || errno == EWOULDBLOCK))
            return;
        if (count <= 0 || count % sizeof(input_event) != 0) {
            fail(count < 0 ? readError() : "Поток событий клавиатуры недоступен.");
            return;
        }
        for (ssize_t i = 0; i < count / static_cast<ssize_t>(sizeof(input_event)); ++i) {
            const bool toggle = detector_.process(events[i].type, events[i].code, events[i].value);
            if (events[i].type == EV_SYN && events[i].code == SYN_DROPPED) {
                startHoldTimer_.stop();
                startHeld_ = false;
                pressedKeys_.clear();
            } else if (detector_.synchronized() && events[i].type == EV_KEY) {
                if (events[i].code == KEY_LEFTMETA) {
                    if (events[i].value == 1 && !startHeld_) {
                        startHeld_ = true;
                        if (!grabber_.locked() && pressedKeys_.empty())
                            startHoldTimer_.start();
                    } else if (events[i].value == 0) {
                        startHeld_ = false;
                        startHoldTimer_.stop();
                    }
                } else if (events[i].value == 1) {
                    startHoldTimer_.stop();
                }
                if (events[i].value == 1)
                    pressedKeys_.insert(events[i].code);
                else if (events[i].value == 0)
                    pressedKeys_.erase(events[i].code);
            }
            if (!grabber_.locked() && detector_.synchronized() && events[i].type == EV_KEY &&
                events[i].code == KEY_SYSRQ && events[i].value == 1) {
                const unsigned long generation = generation_;
                QTimer::singleShot(0, this, [this, generation]() {
                    if (generation == generation_ && !grabber_.locked() && screenshotTriggered_)
                        screenshotTriggered_();
                });
            }
            if (toggle) {
                notifier_->setEnabled(false);
                const unsigned long generation = generation_;
                QTimer::singleShot(0, this, [this, generation]() {
                    if (generation == generation_ && triggered_)
                        triggered_();
                });
                return;
            }
            if (!grabber_.locked() && detector_.synchronized() && events[i].type == EV_KEY &&
                events[i].code == KEY_S && events[i].value == 1 &&
                pressedKeys_.size() == 2 && pressedKeys_.count(KEY_LEFTMETA)) {
                const unsigned long generation = generation_;
                QTimer::singleShot(0, this, [this, generation]() {
                    if (generation == generation_ && !grabber_.locked() && searchTriggered_)
                        searchTriggered_();
                });
            }
        }
    }
}

void KeyboardShortcut::fail(const std::string &error)
{
    startHoldTimer_.stop();
    notifier_->setEnabled(false);
    const unsigned long generation = generation_;
    QTimer::singleShot(0, this, [this, generation, error]() {
        if (generation == generation_) {
            stop();
            if (error_)
                error_(error);
        }
    });
}
