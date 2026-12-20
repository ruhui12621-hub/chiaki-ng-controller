#include <initializer_list>
#include "obsretry.h"
#include <cassert>
int main()
{
    ObsRetry r;
    assert(!r.begin());
    r.start();
    for (int delay : {2000, 4000, 8000}) {
        assert(r.begin() && !r.begin());
        assert(r.failed() == delay && !r.begin());
        assert(r.failed() == 0);
        r.resume();
    }
    assert(r.begin() && r.failed() == -1 && !r.begin());
    r.start();
    assert(r.begin() && r.failed() == 2000);
    r.resume();
    assert(r.begin());
    r.connected();
    assert(r.failed() == 2000);
    r.stop();
    r.resume();
    assert(!r.begin() && r.failed() == 0);
    r.start();
    assert(r.begin());
    r.stop();
    r.connected();
    assert(r.failed() == 0);
    r.start(true);
    for (int delay : {2000, 4000, 8000}) {
        assert(r.manual && r.begin() && r.failed() == delay);
        r.resume();
    }
    assert(r.begin() && r.failed() == -1 && !r.manual);
    r.start(true);
    assert(r.begin());
    r.connected();
    assert(!r.manual && r.failed() == 0);
    r.start(true);
    assert(r.begin() && r.failed() == 2000);
    r.stop();
    r.resume();
    assert(!r.manual && !r.begin());
}
