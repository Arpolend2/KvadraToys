#include "../src/orientationlock.h"

#include <cassert>

int main()
{
    OrientationLock lock;
    assert(!lock.known() && !lock.shouldLock());
    lock.observe(QOrientationReading::FaceUp);
    assert(!lock.known() && !lock.shouldLock());

    lock.observe(QOrientationReading::TopUp);
    assert(lock.known() && lock.portrait() && lock.shouldLock());
    assert(!lock.toggleManual());
    lock.observe(QOrientationReading::FaceDown);
    assert(lock.portrait() && lock.shouldLock());
    lock.observe(QOrientationReading::RightUp);
    assert(!lock.portrait() && !lock.shouldLock());

    assert(lock.toggleManual() && lock.shouldLock());
    lock.observe(QOrientationReading::TopDown);
    assert(lock.portrait() && lock.shouldLock());
    assert(!lock.toggleManual());
    lock.observe(QOrientationReading::LeftUp);
    assert(!lock.portrait() && lock.shouldLock());
    assert(lock.toggleManual() && !lock.shouldLock());

    lock.observe(QOrientationReading::TopUp);
    lock.clearManual();
    assert(lock.shouldLock());
    lock.observe(QOrientationReading::LeftUp);
    assert(!lock.shouldLock());
}
