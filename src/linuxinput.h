#pragma once
#include "inputgrabber.h"

class LinuxInput : public InputBackend {
public:
    static bool eventPaths(const std::string &deviceDirectory,
                           std::vector<std::string> &result, std::string &error);
    bool candidates(std::vector<InputCandidate> &result, std::string &error) override;
    int openDevice(const std::string &path, std::string &error) override;
    bool identity(int fd, InputIdentity &result, std::string &error) override;
    bool grab(int fd, std::string &error) override;
    bool keysReleased(int fd, std::string &error) override;
    bool connected(int fd) override;
    void closeDevice(int fd) override;
};
