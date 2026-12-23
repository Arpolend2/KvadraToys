#include "inputgrabber.h"

#include <algorithm>

namespace {
const char *const names[] = {
    "Kvadra_T Keyboard K001",
    "Kvadra_T Keyboard K001 Consumer Control",
    "Kvadra_T Keyboard K001 System Control",
    "Kvadra_T Keyboard K001 Wireless Radio Control",
    "Kvadra_T Keyboard K001 Mouse"
};
const size_t deviceCount = sizeof(names) / sizeof(names[0]);

std::string parentPath(const std::string &path)
{
    const std::string::size_type pos = path.rfind("/input");
    if (pos == std::string::npos || pos + 6 == path.size())
        return std::string();
    for (size_t i = pos + 6; i < path.size(); ++i) {
        if (path[i] < '0' || path[i] > '9')
            return std::string();
    }
    return path.substr(0, pos);
}
}

InputGrabber::InputGrabber(InputBackend &backend) : backend_(backend) {}
InputGrabber::~InputGrabber() { unlock(); }

int InputGrabber::openKeyboard(std::string &error)
{
    error.clear();
    std::vector<InputCandidate> found;
    if (!backend_.candidates(found, error))
        return -1;
    const auto matches = [](const InputCandidate &item) { return item.name == names[0]; };
    if (std::count_if(found.begin(), found.end(), matches) != 1) {
        error = "Не удалось однозначно определить клавиатуру K001.";
        return -1;
    }
    const auto item = std::find_if(found.begin(), found.end(), matches);
    const int fd = backend_.openDevice(item->path, error);
    if (fd < 0)
        return -1;
    InputIdentity identity;
    if (!backend_.identity(fd, identity, error)) {
        backend_.closeDevice(fd);
        return -1;
    }
    if (identity.bus != 0x03 || identity.vendor != 0x1c4f ||
        identity.product != 0x0063 || identity.name != item->name ||
        parentPath(identity.physicalPath).empty()) {
        error = "Не удалось безопасно определить клавиатуру K001.";
        backend_.closeDevice(fd);
        return -1;
    }
    return fd;
}

bool InputGrabber::lock(std::string &error)
{
    error.clear();
    if (locked())
        return true;

    std::vector<InputCandidate> found;
    if (!backend_.candidates(found, error))
        return false;

    std::vector<InputCandidate> selected;
    for (size_t i = 0; i < deviceCount; ++i) {
        auto match = std::find_if(found.begin(), found.end(), [i](const InputCandidate &item) {
            return item.name == names[i];
        });
        if (match == found.end()) {
            error = "Не найдены все устройства клавиатуры и тачпада K001.";
            return false;
        }
        if (std::count_if(found.begin(), found.end(), [i](const InputCandidate &item) {
                return item.name == names[i];
            }) != 1) {
            error = "Обнаружено несколько устройств K001; блокировка отменена.";
            return false;
        }
        selected.push_back(*match);
    }

    std::string parent;
    for (const InputCandidate &item : selected) {
        const int fd = backend_.openDevice(item.path, error);
        if (fd < 0) {
            unlock();
            return false;
        }
        descriptors_.push_back(fd);
        InputIdentity identity;
        if (!backend_.identity(fd, identity, error)) {
            unlock();
            return false;
        }
        const std::string currentParent = parentPath(identity.physicalPath);
        if (identity.bus != 0x03 || identity.vendor != 0x1c4f ||
            identity.product != 0x0063 || identity.name != item.name ||
            currentParent.empty() || (!parent.empty() && parent != currentParent)) {
            error = "Не удалось безопасно определить устройства K001.";
            unlock();
            return false;
        }
        parent = currentParent;
    }

    for (int fd : descriptors_) {
        if (!backend_.keysReleased(fd, error)) {
            unlock();
            return false;
        }
    }
    for (int fd : descriptors_) {
        if (!backend_.grab(fd, error) || !backend_.keysReleased(fd, error)) {
            unlock();
            return false;
        }
    }
    return true;
}

void InputGrabber::unlock()
{
    for (int fd : descriptors_)
        backend_.closeDevice(fd);
    descriptors_.clear();
}

bool InputGrabber::locked() const { return !descriptors_.empty(); }
int InputGrabber::keyboardFd() const { return locked() ? descriptors_.front() : -1; }

bool InputGrabber::checkConnected()
{
    for (int fd : descriptors_) {
        if (!backend_.connected(fd)) {
            unlock();
            return false;
        }
    }
    return true;
}
