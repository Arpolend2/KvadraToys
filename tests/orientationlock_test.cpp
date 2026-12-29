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
    assert(lock.shouldLock());
    lock.observe(QOrientationReading::LeftUp);
    assert(!lock.shouldLock());

    lock.setManual(true);
    assert(lock.manual() && lock.shouldLock());
    lock.observe(QOrientationReading::FaceUp);
    assert(lock.manual() && lock.shouldLock());
    lock.setManual(false);
    assert(!lock.manual() && !lock.shouldLock());

    OrientationLock restored;
    restored.setManual(true);
    restored.observe(QOrientationReading::RightUp);
    assert(restored.manual() && restored.shouldLock());
}
