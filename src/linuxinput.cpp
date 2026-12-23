#include "linuxinput.h"

#include <cerrno>
#include <cstring>
#include <dirent.h>
#include <fcntl.h>
#include <linux/input.h>
#include <poll.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace {
std::string systemError(const char *message)
{
    return std::string(message) + ": " + std::strerror(errno);
}

bool eventToken(const std::string &token)
{
    if (token.size() <= 5 || token.compare(0, 5, "event") != 0)
        return false;
    for (size_t i = 5; i < token.size(); ++i) {
        if (token[i] < '0' || token[i] > '9')
            return false;
    }
    return true;
}

int openEventDevice(const std::string &path, int access, std::string &error)
{
    const int fd = ::open(path.c_str(), access | O_NONBLOCK | O_CLOEXEC | O_NOFOLLOW);
    if (fd < 0) {
        error = systemError("Нет доступа к устройству ввода") + " (" + path + ")";
        return -1;
    }
    struct stat status;
    if (::fstat(fd, &status) != 0) {
        error = systemError("Не удалось проверить устройство ввода");
        ::close(fd);
        return -1;
    }
    if (!S_ISCHR(status.st_mode)) {
        error = "Устройство ввода имеет неверный тип.";
        ::close(fd);
        return -1;
    }
    return fd;
}
}

bool LinuxInput::candidates(std::vector<InputCandidate> &result, std::string &error)
{
    std::vector<std::string> paths;
    if (!eventPaths("/dev/input", paths, error))
        return false;
    std::vector<InputCandidate> found;
    for (const std::string &path : paths) {
        const int fd = openDevice(path, error);
        if (fd < 0)
            return false;
        char name[256] = {};
        if (::ioctl(fd, EVIOCGNAME(sizeof(name)), name) < 0) {
            error = systemError("Не удалось прочитать имя устройства ввода") + " (" + path + ")";
            ::close(fd);
            return false;
        }
        ::close(fd);
        name[sizeof(name) - 1] = '\0';
        if (!name[0]) {
            error = "Пустое имя устройства ввода: " + path;
            return false;
        }
        found.push_back({name, path});
    }
    result.swap(found);
    return true;
}

bool LinuxInput::eventPaths(const std::string &deviceDirectory,
                            std::vector<std::string> &result, std::string &error)
{
    DIR *directory = ::opendir(deviceDirectory.c_str());
    if (!directory) {
        error = systemError("Не удалось открыть каталог устройств ввода");
        return false;
    }
    std::vector<std::string> found;
    for (;;) {
        errno = 0;
        const struct dirent *entry = ::readdir(directory);
        if (!entry) {
            if (errno) {
                error = systemError("Не удалось прочитать каталог устройств ввода");
                ::closedir(directory);
                return false;
            }
            break;
        }
        const std::string token = entry->d_name;
        if (!eventToken(token))
            continue;
        found.push_back(deviceDirectory + "/" + token);
    }
    if (::closedir(directory) != 0) {
        error = systemError("Не удалось закрыть каталог устройств ввода");
        return false;
    }
    result.swap(found);
    return true;
}

int LinuxInput::openDevice(const std::string &path, std::string &error)
{
    return openEventDevice(path, O_RDONLY, error);
}

bool LinuxInput::identity(int fd, InputIdentity &result, std::string &error)
{
    struct input_id id = {};
    char name[256] = {};
    char phys[256] = {};
    if (::ioctl(fd, EVIOCGID, &id) < 0 ||
        ::ioctl(fd, EVIOCGNAME(sizeof(name)), name) < 0 ||
        ::ioctl(fd, EVIOCGPHYS(sizeof(phys)), phys) < 0) {
        error = systemError("Не удалось определить устройство ввода");
        return false;
    }
    result = {id.bustype, id.vendor, id.product, name, phys};
    return true;
}

bool LinuxInput::grab(int fd, std::string &error)
{
    if (::ioctl(fd, EVIOCGRAB, 1) < 0) {
        error = systemError("Не удалось отключить устройство ввода");
        return false;
    }
    return true;
}

bool LinuxInput::keysReleased(int fd, std::string &error)
{
    unsigned char keys[(KEY_MAX + 8) / 8] = {};
    if (::ioctl(fd, EVIOCGKEY(sizeof(keys)), keys) < 0) {
        error = systemError("Не удалось проверить состояние клавиш");
        return false;
    }
    for (unsigned char byte : keys) {
        if (byte) {
            error = "Отпустите все клавиши и кнопки тачпада и повторите.";
            return false;
        }
    }
    return true;
}

bool LinuxInput::connected(int fd)
{
    struct pollfd descriptor = {fd, 0, 0};
    int status;
    do {
        status = ::poll(&descriptor, 1, 0);
    } while (status < 0 && errno == EINTR);
    return status >= 0 && !(descriptor.revents & (POLLERR | POLLHUP | POLLNVAL));
}

void LinuxInput::closeDevice(int fd) { ::close(fd); }
