#include "../src/inputgrabber.h"
#include "../src/keyboardshortcut.h"

#include <QCoreApplication>
#include <QEventLoop>
#include <QTimer>

#include <cassert>
#include <fcntl.h>
#include <map>
#include <unistd.h>

namespace {
const char *const names[] = {
    "Kvadra_T Keyboard K001",
    "Kvadra_T Keyboard K001 Consumer Control",
    "Kvadra_T Keyboard K001 System Control",
    "Kvadra_T Keyboard K001 Wireless Radio Control",
    "Kvadra_T Keyboard K001 Mouse"
};

class PipeInput : public InputBackend {
public:
    PipeInput()
    {
        assert(::pipe(pipe_) == 0);
        assert(::fcntl(pipe_[0], F_SETFL, O_NONBLOCK) == 0);
    }
    ~PipeInput() override
    {
        assert(opened.empty());
        ::close(pipe_[0]);
        if (pipe_[1] >= 0)
            ::close(pipe_[1]);
    }
    bool candidates(std::vector<InputCandidate> &result, std::string &) override
    {
        for (int i = 0; i < 5; ++i)
            result.push_back({names[i], std::to_string(i)});
        return true;
    }
    int openDevice(const std::string &path, std::string &) override
    {
        const int fd = ::dup(pipe_[0]);
        assert(fd >= 0);
        opened[fd] = std::stoi(path);
        return fd;
    }
    bool identity(int fd, InputIdentity &result, std::string &) override
    {
        result = {3, 0x1c4f, 0x0063, names[opened.at(fd)], "usb-test-1/input0"};
        return true;
    }
    bool grab(int, std::string &) override { return true; }
    bool keysReleased(int, std::string &) override { return true; }
    bool connected(int) override { return true; }
    void closeDevice(int fd) override
    {
        assert(opened.erase(fd) == 1);
        assert(::close(fd) == 0);
    }
    void sendChord(bool dropped = false)
    {
        const unsigned short keys[] = {KEY_Q, KEY_W, KEY_E, KEY_R};
        std::vector<input_event> events;
        for (unsigned short key : keys) {
            input_event event = {};
            event.type = EV_KEY;
            event.code = key;
            event.value = 1;
            events.push_back(event);
        }
        if (dropped) {
            input_event event = {};
            event.type = EV_SYN;
            event.code = SYN_DROPPED;
            events.push_back(event);
            event.code = SYN_REPORT;
            events.push_back(event);
        }
        for (unsigned short key : keys) {
            input_event event = {};
            event.type = EV_KEY;
            event.code = key;
            events.push_back(event);
        }
        const size_t bytes = events.size() * sizeof(input_event);
        assert(::write(pipe_[1], events.data(), bytes) == static_cast<ssize_t>(bytes));
    }
    void disconnect()
    {
        assert(::close(pipe_[1]) == 0);
        pipe_[1] = -1;
    }
    void send(unsigned short type, unsigned short code, int value)
    {
        input_event event = {};
        event.type = type;
        event.code = code;
        event.value = value;
        assert(::write(pipe_[1], &event, sizeof(event)) == sizeof(event));
    }
    std::map<int, int> opened;

private:
    int pipe_[2] = {-1, -1};
};

void processEvents(int milliseconds = 50)
{
    QEventLoop loop;
    QTimer::singleShot(milliseconds, &loop, &QEventLoop::quit);
    loop.exec();
}
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    PipeInput backend;
    {
        InputGrabber grabber(backend);
        KeyboardShortcut shortcut(grabber, backend);
        std::string error;
        int toggles = 0;
        int screenshots = 0;
        int openings = 0;
        int searches = 0;
        shortcut.setSearchTriggered([&]() { ++searches; });
        shortcut.setLongStartTriggered([&]() { ++openings; });
        shortcut.setScreenshotTriggered([&]() { ++screenshots; });
        shortcut.setError([&](const std::string &message) { error = message; });
        shortcut.setTriggered([&]() {
            shortcut.stop();
            if (grabber.locked())
                grabber.unlock();
            else
                assert(grabber.lock(error));
            assert(shortcut.start(error));
            ++toggles;
        });
        assert(shortcut.start(error));
        backend.send(EV_KEY, KEY_LEFTMETA, 1);
        processEvents();
        backend.send(EV_KEY, KEY_LEFTMETA, 0);
        processEvents(1100);
        assert(openings == 0);
        backend.send(EV_KEY, KEY_LEFTMETA, 1);
        processEvents(1100);
        assert(openings == 1);
        backend.send(EV_KEY, KEY_LEFTMETA, 2);
        processEvents(1100);
        assert(openings == 1);
        backend.send(EV_KEY, KEY_LEFTMETA, 0);
        backend.send(EV_KEY, KEY_LEFTMETA, 1);
        backend.send(EV_KEY, KEY_D, 1);
        processEvents(1100);
        assert(openings == 1);
        backend.send(EV_KEY, KEY_D, 0);
        backend.send(EV_KEY, KEY_LEFTMETA, 0);
        backend.send(EV_KEY, KEY_LEFTALT, 1);
        backend.send(EV_KEY, KEY_LEFTMETA, 1);
        processEvents(1100);
        assert(openings == 1);
        backend.send(EV_KEY, KEY_LEFTALT, 0);
        backend.send(EV_KEY, KEY_LEFTMETA, 0);
        backend.send(EV_KEY, KEY_LEFTMETA, 1);
        backend.send(EV_SYN, SYN_DROPPED, 0);
        backend.send(EV_SYN, SYN_REPORT, 0);
        processEvents(1100);
        assert(openings == 1);
        backend.send(EV_KEY, KEY_LEFTMETA, 0);
        backend.send(EV_KEY, KEY_SYSRQ, 1);
        backend.send(EV_KEY, KEY_SYSRQ, 2);
        backend.send(EV_KEY, KEY_SYSRQ, 0);
        processEvents();
        assert(screenshots == 1);
        backend.send(EV_KEY, KEY_LEFTMETA, 1);
        backend.send(EV_KEY, KEY_S, 1);
        backend.send(EV_KEY, KEY_S, 2);
        backend.send(EV_KEY, KEY_S, 0);
        backend.send(EV_KEY, KEY_LEFTMETA, 0);
        processEvents(1100);
        assert(searches == 1 && openings == 1);
        backend.send(EV_KEY, KEY_LEFTCTRL, 1);
        backend.send(EV_KEY, KEY_LEFTMETA, 1);
        backend.send(EV_KEY, KEY_S, 1);
        backend.send(EV_KEY, KEY_S, 0);
        backend.send(EV_KEY, KEY_LEFTMETA, 0);
        backend.send(EV_KEY, KEY_LEFTCTRL, 0);
        processEvents();
        assert(searches == 1);
        backend.send(EV_SYN, SYN_DROPPED, 0);
        backend.send(EV_KEY, KEY_LEFTMETA, 1);
        backend.send(EV_KEY, KEY_S, 1);
        backend.send(EV_KEY, KEY_SYSRQ, 1);
        backend.send(EV_SYN, SYN_REPORT, 0);
        processEvents();
        assert(screenshots == 1);
        assert(searches == 1);
        backend.sendChord();
        processEvents();
        assert(toggles == 1 && grabber.locked() && shortcut.running());
        backend.send(EV_KEY, KEY_LEFTMETA, 1);
        backend.send(EV_KEY, KEY_S, 1);
        backend.send(EV_KEY, KEY_S, 0);
        backend.send(EV_KEY, KEY_LEFTMETA, 0);
        processEvents();
        assert(searches == 1);
        backend.send(EV_KEY, KEY_LEFTMETA, 1);
        processEvents(1100);
        assert(openings == 1);
        backend.send(EV_KEY, KEY_LEFTMETA, 0);
        backend.send(EV_KEY, KEY_LEFTMETA, 1);
        backend.send(EV_KEY, KEY_D, 1);
        processEvents(1100);
        assert(openings == 1 && toggles == 1 && grabber.locked());
        backend.send(EV_KEY, KEY_D, 0);
        backend.send(EV_KEY, KEY_LEFTMETA, 0);
        backend.send(EV_KEY, KEY_SYSRQ, 1);
        processEvents();
        assert(screenshots == 1);
        backend.sendChord(true);
        processEvents();
        assert(toggles == 1 && grabber.locked());
        backend.sendChord();
        processEvents();
        assert(toggles == 2 && !grabber.locked() && shortcut.running());
        backend.disconnect();
        processEvents();
        assert(!shortcut.running() && !error.empty());
    }
}
