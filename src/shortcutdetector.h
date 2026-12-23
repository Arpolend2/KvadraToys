#pragma once

#include <linux/input.h>

class ShortcutDetector {
public:
    bool process(unsigned short type, unsigned short code, int value)
    {
        if (type == EV_SYN && code == SYN_DROPPED) {
            reset();
            dropping_ = true;
            return false;
        }
        if (dropping_) {
            if (type == EV_SYN && code == SYN_REPORT)
                dropping_ = false;
            return false;
        }
        if (type != EV_KEY || (value != 0 && value != 1))
            return false;

        unsigned int bit = 0;
        switch (code) {
        case KEY_Q: bit = 1; break;
        case KEY_W: bit = 2; break;
        case KEY_E: bit = 4; break;
        case KEY_R: bit = 8; break;
        default: return false;
        }
        if (value)
            pressed_ |= bit;
        else
            pressed_ &= ~bit;
        if (pressed_ == 15)
            armed_ = true;
        if (armed_ && pressed_ == 0) {
            armed_ = false;
            return true;
        }
        return false;
    }

    void reset()
    {
        pressed_ = 0;
        armed_ = false;
        dropping_ = false;
    }

    bool synchronized() const { return !dropping_; }

private:
    unsigned int pressed_ = 0;
    bool armed_ = false;
    bool dropping_ = false;
};
