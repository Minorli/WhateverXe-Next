// CPU-only tests: clang++ -std=c++14 -fsanitize=address,undefined tests/tgl_orphan.cpp
#include "../WhateverXe/kern_tgl_orphan.hpp"
#include <cassert>
#include <cstdio>

using namespace TGLOrphan;

static constexpr uint64_t MinNs = 10000000000ULL; // 10 s, as in the reference logic

int main() {
	Table t {};
	// First observation starts an episode.
	assert(observe(t, 10, 3830, 3829, 0, MinNs) == 1);
	assert(t.current[10].timeouts == 1);
	// Same pair counts as the same episode.
	assert(observe(t, 10, 3830, 3829, 6000000000ULL, MinNs) == 2);
	assert(observe(t, 10, 3830, 3829, 12000000000ULL, MinNs) == 3);
	assert(isLoop(t.current[10], MinNs));
	// A different pair closes the episode and logs it.
	assert(observe(t, 10, 3831, 3829, 18000000000ULL, MinNs) == 1);
	assert(t.logNext == 1);
	assert(t.loops == 1); // the closed episode was a loop (3 timeouts, 11 s)
	assert(t.log[0].idx == 10 && t.log[0].sent == 3830 && t.log[0].done == 3829);
	assert(t.log[0].timeouts == 3);
	// A short episode is logged but not counted as a loop.
	t.logNext = 0;
	t.loops = 0;
	Table u {};
	assert(observe(u, 3, 5, 5, 0, MinNs) == 1);
	assert(observe(u, 3, 6, 5, 100, MinNs) == 1);
	assert(u.logNext == 1 && u.loops == 0);
	// Indices are independent.
	Table v {};
	assert(observe(v, 0, 1, 0, 0, MinNs) == 1);
	assert(observe(v, 63, 9, 8, 0, MinNs) == 1);
	assert(observe(v, 0, 1, 0, 1000000000ULL, MinNs) == 2);
	assert(v.current[0].timeouts == 2 && v.current[63].timeouts == 1);
	// The log is a ring: more than LogSlots episodes keeps the newest ones.
	Table w {};
	for (unsigned i = 0; i < LogSlots + 3; ++i) {
		observe(w, 1, 100 + i, 50, 0, MinNs);       // starts episode i
		observe(w, 1, 100 + i + 1, 50, 10, MinNs);  // closes it
	}
	assert(w.logNext == LogSlots + 3);
	const auto &newest = w.log[(w.logNext - 1) % LogSlots];
	assert(newest.sent == 100 + LogSlots + 2);
	// isLoop requires both timeouts and elapsed time.
	Episode e {0, 9999999999ULL, 1, 2, 1, 3};
	assert(!isLoop(e, MinNs));
	e.last = MinNs;
	assert(isLoop(e, MinNs));
	e.timeouts = 2;
	assert(!isLoop(e, MinNs));
	// Guards: the completion requires every condition; each violation maps to
	// its own reason bit and never completes.
	Guards g {};
	assert(!complete(g));
	assert(reason(g)!=0);
	g.armed=g.stuck=g.gapOK=g.streamer=g.ringIdle=true;
	assert(complete(g) && reason(g)==0);
	auto fails=[&](auto set,uint64_t bit){ Guards x=g;set(x);return reason(x)==bit && !complete(x); };
	assert(fails([](Guards &x){x.armed=false;},ArmedOff));
	assert(fails([](Guards &x){x.stuck=false;},Young));
	assert(fails([](Guards &x){x.gapOK=false;},Gap));
	assert(fails([](Guards &x){x.display=true;},Display));
	assert(fails([](Guards &x){x.sim=true;},Sim));
	assert(fails([](Guards &x){x.streamer=false;},NoStreamer));
	assert(fails([](Guards &x){x.owner=true;},Owner));
	assert(fails([](Guards &x){x.ringIdle=false;},RingBusy));
	assert(fails([](Guards &x){x.ringUnreadable=true;},RingUnreadable));
	// Ring idle matches the native masked comparison.
	assert(ringIdle(0x2a0,0x2a0));
	assert(ringIdle(0x2000,0x2000));
	assert(!ringIdle(0x1000,0x2a0));
	assert(!ringIdle(0x2a4,0x2a0));
	assert(ringIdle(0x2a2,0x2a4));      // low bits masked, same offset
	// Teardown sites: the three verified callers and their context offsets.
	assert(siteIndex(0x6956F)==0 && siteIndex(0x56AD)==1 && siteIndex(0x2F25F)==2);
	assert(siteIndex(0x6956E)==-1 && siteIndex(0)==-1);
	assert(Sites[0].hwOffset[0]==0x1298 && Sites[1].hwOffset[0]==0x1128);
	assert(Sites[2].hwOffset[0]==0x6A8 && Sites[2].hwOffset[1]==0x6B0);
	// A teardown mark only excuses the contexts it is destroying.
	Mark mark {};
	int dummy1=0,dummy2=0;
	mark.hwctx[0]=&dummy1;mark.hwctx[1]=nullptr;
	assert(dyingContext(&mark,&dummy1));
	assert(!dyingContext(&mark,&dummy2));
	assert(!dyingContext(nullptr,&dummy1));
	assert(!dyingContext(&mark,nullptr));
	// Owner blocks unless the owning context is the one being torn down.
	assert(ownerBlocks(true,false));
	assert(!ownerBlocks(true,true));
	assert(!ownerBlocks(false,false));
	assert(!ownerBlocks(false,true));
	printf("TGLOrphan logic: all cases passed\n");
	return 0;
}
