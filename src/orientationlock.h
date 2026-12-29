#pragma once

#include <QOrientationReading>

class OrientationLock {
public:
    void observe(QOrientationReading::Orientation orientation)
    {
        switch (orientation) {
        case QOrientationReading::TopUp:
        case QOrientationReading::TopDown:
            portrait_ = true;
            known_ = true;
            break;
        case QOrientationReading::LeftUp:
        case QOrientationReading::RightUp:
            portrait_ = false;
            known_ = true;
            break;
        default:
            break;
        }
    }

    bool toggleManual()
    {
        if (portrait_)
            return false;
        manual_ = !manual_;
        return true;
    }

    void setManual(bool enabled) { manual_ = enabled; }
    bool manual() const { return manual_; }
    bool known() const { return known_; }
    bool portrait() const { return portrait_; }
    bool shouldLock() const { return portrait_ || manual_; }

private:
    bool known_ = false;
    bool portrait_ = false;
    bool manual_ = false;
};
