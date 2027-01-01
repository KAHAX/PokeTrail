#include "../mac/pointer_visibility.h"
#include <cstdio>
#include <cassert>
#include <initializer_list>

struct FakeCursor {
    bool supports=true, allowHide=true, allowShow=true, staysVisible=false;
    bool property=false, drawn=true;
    int enables=0, restores=0, hideCalls=0, showCalls=0, hides=0, shows=0;
    bool enableBackground() {
        assert(!property);
        ++enables;
        return property=supports;
    }
    void restoreBackground() {
        if (property) ++restores;
        property=false;
    }
    bool hide() {
        assert(hides==shows);
        ++hideCalls;
        if (!allowHide) return false;
        ++hides;
        drawn=staysVisible;
        return true;
    }
    bool show() {
        assert(hides==shows+1);
        ++showCalls;
        if (!allowShow) return false;
        ++shows;
        drawn=true;
        return true;
    }
    bool visible() { return drawn; }
};

struct Session {
    pt::PointerVisibility<FakeCursor> cursor{};
    FakeCursor &b=cursor.backend;
    double time=1200;
    void step(bool wanted=true,bool active=false,double delta=1.0/120) {
        time+=delta;
        int before=b.hideCalls;
        cursor.update(time,wanted,active);
        assert(b.hides-b.shows==int(cursor.owned));
        assert(!cursor.hidden || cursor.owned);
        if (!wanted || (!active && !b.supports)) assert(b.hideCalls==before);
        if (!wanted && b.allowShow) {
            assert(!cursor.owned && !cursor.hidden && !b.property);
            assert(b.shows==b.hides);
        }
    }
    void run(int frames,bool wanted=true,bool active=false) {
        for (int i=0;i<frames;++i) step(wanted,active);
    }
    void stable(bool active=false) {
        run(120,true,active);
        assert(cursor.owned && cursor.hidden && !b.drawn);
    }
    void end() {
        step(false);
        int shows=b.showCalls;
        run(30,false);
        assert(b.drawn && b.showCalls==shows);
    }
};

template<class Test> void check(const char *name,Test test) {
    Session s;
    test(s,s.b);
    s.end();
    if (s.b.supports) assert(s.b.enables==s.b.restores);
    std::printf("PASS %s\n",name);
}

int main() {
    check("idle / keep native",[](Session &s,FakeCursor &b) {
        s.run(600,false);
        s.run(600,false,true);
        assert(!b.enables && !b.hideCalls && !b.showCalls);
    });
    check("other process owns hide",[](Session &s,FakeCursor &b) {
        b.drawn=false;
        b.allowHide=false;
        s.run(1200);
        s.step(false);
        assert(!b.showCalls && !b.drawn && !s.cursor.owned);
        b.drawn=true;
    });
    check("background / foreground",[](Session &s,FakeCursor &b) {
        s.stable();
        s.stable(true);
        s.stable();
        assert(b.enables==1 && b.hides==1 && b.showCalls==0);
    });
    check("pause / resume 100 cycles",[](Session &s,FakeCursor &b) {
        for (int i=0;i<100;++i) {
            s.stable(i%2==0);
            s.end();
        }
        assert(b.hides==100 && b.shows==100 && b.enables==100);
    });
    check("single-frame visibility glitch",[](Session &s,FakeCursor &b) {
        s.stable();
        for (int hz : {120,60,40}) {
            for (int phase=0;phase<8;++phase) {
                s.run(phase);
                b.drawn=true;
                s.step(true,false,1.0/hz);
                b.drawn=false;
                s.stable();
            }
        }
        assert(b.hides==1 && b.showCalls==0 && b.enables==1);
    });
    check("native cursor restored 20 times",[](Session &s,FakeCursor &b) {
        s.stable();
        for (int i=0;i<20;++i) {
            b.drawn=true;
            s.step(true,i%2==0);
            assert(b.showCalls==i);
            s.step(true,i%2==0);
            s.stable(i%2==0);
            assert(s.cursor.hidden && !b.drawn);
        }
        assert(b.enables==1 && b.hides==21 && b.shows==20);
    });
    check("hide refused then allowed",[](Session &s,FakeCursor &b) {
        b.allowHide=false;
        s.run(3600);
        assert(!s.cursor.hidden && !s.cursor.owned && !b.showCalls);
        assert(b.hideCalls>0 && b.hideCalls<300 && b.enables==1);
        b.allowHide=true;
        s.run(3600);
        s.stable();
    });
    for (bool delayed : {false,true}) {
        check(delayed ? "late hide after backoff" : "instant hide after backoff",
            [delayed](Session &s,FakeCursor &b) {
                b.allowHide=false;
                s.run(3600);
                b.allowHide=true;
                b.staysVisible=delayed;
                int confirmed=0;
                for (int i=0;i<3600;++i) {
                    if (delayed && b.hides && ++confirmed==2) {
                        b.staysVisible=false;
                        b.drawn=false;
                    }
                    s.step();
                    assert(b.drawn || s.cursor.hidden);
                }
                s.stable();
            });
    }
    check("hide succeeds but stays visible",[](Session &s,FakeCursor &b) {
        b.staysVisible=true;
        int fallback=0;
        for (int i=0;i<3600;++i) {
            s.step();
            fallback+=!s.cursor.hidden;
        }
        assert(b.drawn && fallback>1800 && b.hides>1 && b.hides<300);
        assert(b.enables==1);
        b.staysVisible=false;
        s.run(3600);
        s.stable();
    });
    check("unsupported background",[](Session &s,FakeCursor &b) {
        b.supports=false;
        s.run(1200);
        assert(!s.cursor.hidden && b.hideCalls==0);
        s.stable(true);
        b.drawn=true;
        s.run(1200);
        assert(!s.cursor.hidden && b.hideCalls==1);
        s.stable(true);
        assert(b.enables==1 && b.hideCalls==2);
    });
    check("show refused during recovery",[](Session &s,FakeCursor &b) {
        s.stable();
        b.allowShow=false;
        b.drawn=true;
        s.run(3600);
        assert(s.cursor.owned && !s.cursor.hidden);
        assert(b.hideCalls==1 && b.showCalls>0 && b.shows==0);
        b.allowShow=true;
        s.run(3600);
        s.stable();
        assert(b.hides==2 && b.shows==1);
    });
    check("show refused while stopping",[](Session &s,FakeCursor &b) {
        s.stable();
        b.allowShow=false;
        s.step(false);
        assert(b.showCalls==1 && s.cursor.owned);
        s.run(120,false);
        assert(b.hideCalls==1 && b.shows==0);
        b.allowShow=true;
        s.end();
        s.stable();
    });
    check("disable during transient loss",[](Session &s,FakeCursor &b) {
        s.stable();
        b.drawn=true;
        s.step();
        s.end();
        assert(b.hides==1 && b.shows==1);
        s.stable();
    });
    check("stop during retry delay",[](Session &s,FakeCursor &b) {
        b.allowHide=false;
        s.run(1200);
        s.end();
        b.allowHide=true;
        s.stable();
        assert(b.enables==2 && b.restores==1 && b.hides==1);
    });
    check("irregular transitions",[](Session &s,FakeCursor &b) {
        unsigned seed=0x9b1287d2u;
        auto next=[&] { seed=seed*1664525u+1013904223u;return seed>>12; };
        for (int i=0;i<50000;++i) {
            if (next()%19==0) b.drawn=true;
            b.allowHide=next()%13!=0;
            b.allowShow=next()%7!=0;
            b.staysVisible=next()%17==0;
            s.step(next()%80!=0,next()%2!=0,(1+next()%40)/1000.0);
        }
        b.allowShow=b.allowHide=true;
        b.staysVisible=false;
        s.end();
        s.stable();
    });
}
