#pragma once

#include <string>
#include <vector>

struct InputCandidate {
    std::string name;
    std::string path;
};

struct InputIdentity {
    unsigned short bus;
    unsigned short vendor;
    unsigned short product;
    std::string name;
    std::string physicalPath;
};

class InputBackend {
public:
    virtual ~InputBackend() {}
    virtual bool candidates(std::vector<InputCandidate> &result, std::string &error) = 0;
    virtual int openDevice(const std::string &path, std::string &error) = 0;
    virtual bool identity(int fd, InputIdentity &result, std::string &error) = 0;
    virtual bool grab(int fd, std::string &error) = 0;
    virtual bool keysReleased(int fd, std::string &error) = 0;
    virtual bool connected(int fd) = 0;
    virtual void closeDevice(int fd) = 0;
};

class InputGrabber {
public:
    explicit InputGrabber(InputBackend &backend);
    ~InputGrabber();
    InputGrabber(const InputGrabber &) = delete;
    InputGrabber &operator=(const InputGrabber &) = delete;

    bool lock(std::string &error);
    void unlock();
    bool locked() const;
    bool checkConnected();
    int openKeyboard(std::string &error);
    int keyboardFd() const;

private:
    InputBackend &backend_;
    std::vector<int> descriptors_;
};
