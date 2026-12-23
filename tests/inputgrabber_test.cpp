#include "../src/inputgrabber.h"
#include "../src/linuxinput.h"
#include "../src/shortcutdetector.h"

#include <cassert>
#include <cstdlib>
#include <fstream>
#include <map>
#include <sys/stat.h>
#include <unistd.h>

namespace {
const char *const names[] = {
    "Kvadra_T Keyboard K001",
    "Kvadra_T Keyboard K001 Consumer Control",
    "Kvadra_T Keyboard K001 System Control",
    "Kvadra_T Keyboard K001 Wireless Radio Control",
    "Kvadra_T Keyboard K001 Mouse"
};

class FakeInput : public InputBackend {
public:
    FakeInput()
    {
        for (int i = 0; i < 5; ++i)
            devices.push_back({names[i], "/dev/input/event" + std::to_string(i + 3)});
    }
    std::vector<InputCandidate> devices;
    std::map<int, std::string> opened;
    int nextFd = 10;
    int grabs = 0;
    int closed = 0;
    int failGrab = -1;
    int pressedAt = -1;
    int keyChecks = 0;
    bool mismatch = false;
    bool unplugged = false;

    bool candidates(std::vector<InputCandidate> &result, std::string &) override
    {
        result = devices;
        return true;
    }
    int openDevice(const std::string &path, std::string &) override
    {
        for (const InputCandidate &item : devices) {
            if (item.path == path) {
                opened[nextFd] = item.name;
                return nextFd++;
            }
        }
        return -1;
    }
    bool identity(int fd, InputIdentity &result, std::string &) override
    {
        result = {3, 0x1c4f, static_cast<unsigned short>(mismatch ? 0x1234 : 0x0063),
                  opened.at(fd), "usb-test-1/input0"};
        return true;
    }
    bool grab(int, std::string &error) override
    {
        if (grabs++ == failGrab) {
            error = "grab failed";
            return false;
        }
        return true;
    }
    bool keysReleased(int, std::string &error) override
    {
        if (keyChecks++ == pressedAt) {
            error = "key pressed";
            return false;
        }
        return true;
    }
    bool connected(int) override { return !unplugged; }
    void closeDevice(int fd) override
    {
        assert(opened.erase(fd) == 1);
        ++closed;
    }
};
}

int main()
{
    {
        ShortcutDetector detector;
        const unsigned short keys[] = {KEY_Q, KEY_W, KEY_E, KEY_R};
        for (unsigned short key : keys)
            assert(!detector.process(EV_KEY, key, 1));
        assert(!detector.process(EV_KEY, KEY_Q, 2));
        for (int i = 0; i < 3; ++i)
            assert(!detector.process(EV_KEY, keys[i], 0));
        assert(detector.process(EV_KEY, keys[3], 0));
        assert(!detector.process(EV_KEY, KEY_R, 0));
        for (unsigned short key : keys)
            assert(!detector.process(EV_KEY, key, 1));
        assert(!detector.process(EV_SYN, SYN_DROPPED, 0));
        assert(!detector.process(EV_SYN, SYN_REPORT, 0));
        for (unsigned short key : keys)
            assert(!detector.process(EV_KEY, key, 0));
    }
    {
        char temporary[] = "/tmp/inputguard-test-XXXXXX";
        const char *created = ::mkdtemp(temporary);
        assert(created);
        const std::string root = created;
        const std::string dev = root + "/dev";
        assert(::mkdir(dev.c_str(), 0700) == 0);
        { std::ofstream file(dev + "/event3"); assert(file); }
        { std::ofstream file(dev + "/event4x"); assert(file); }
        std::vector<std::string> result;
        std::string error;
        assert(LinuxInput::eventPaths(dev, result, error));
        assert(result.size() == 1);
        assert(result[0] == dev + "/event3");
        assert(!LinuxInput::eventPaths(root + "/missing", result, error) && !error.empty());
        assert(::unlink((dev + "/event3").c_str()) == 0);
        assert(::unlink((dev + "/event4x").c_str()) == 0);
        assert(::rmdir(dev.c_str()) == 0);
        assert(::rmdir(root.c_str()) == 0);
    }
    {
        FakeInput backend;
        InputGrabber grabber(backend);
        std::string error;
        const int keyboard = grabber.openKeyboard(error);
        assert(keyboard >= 0 && error.empty());
        backend.closeDevice(keyboard);
        backend.mismatch = true;
        assert(grabber.openKeyboard(error) < 0 && !error.empty());
        assert(backend.opened.empty());
    }
    {
        FakeInput backend;
        {
            InputGrabber grabber(backend);
            std::string error;
            assert(grabber.lock(error) && grabber.locked() && error.empty());
            assert(backend.grabs == 5 && backend.opened.size() == 5);
        }
        assert(backend.closed == 5 && backend.opened.empty());
    }
    {
        FakeInput backend;
        backend.devices.pop_back();
        InputGrabber grabber(backend);
        std::string error;
        assert(!grabber.lock(error) && !grabber.locked() && !error.empty());
        assert(backend.opened.empty());
    }
    {
        FakeInput backend;
        backend.devices.push_back(backend.devices.front());
        InputGrabber grabber(backend);
        std::string error;
        assert(!grabber.lock(error) && !grabber.locked() && !error.empty());
        assert(backend.opened.empty());
    }
    {
        FakeInput backend;
        backend.mismatch = true;
        InputGrabber grabber(backend);
        std::string error;
        assert(!grabber.lock(error) && !grabber.locked() && !error.empty());
        assert(backend.closed == 1 && backend.grabs == 0);
    }
    {
        FakeInput backend;
        backend.failGrab = 2;
        InputGrabber grabber(backend);
        std::string error;
        assert(!grabber.lock(error) && !grabber.locked() && !error.empty());
        assert(backend.closed == 5 && backend.opened.empty());
    }
    {
        FakeInput backend;
        backend.pressedAt = 6;
        InputGrabber grabber(backend);
        std::string error;
        assert(!grabber.lock(error) && !grabber.locked() && !error.empty());
        assert(backend.closed == 5 && backend.opened.empty());
    }
    {
        FakeInput backend;
        InputGrabber grabber(backend);
        std::string error;
        assert(grabber.lock(error));
        backend.unplugged = true;
        assert(!grabber.checkConnected() && !grabber.locked());
        assert(backend.closed == 5 && backend.opened.empty());
    }
}
