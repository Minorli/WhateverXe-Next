// CPU-only tests: clang++ -std=c++14 -fsanitize=address,undefined tests/tgl_orphan.cpp
//
// Contract (kern_tgl_orphan.hpp, docs/G83-Storm-Investigation-20261203.md §6):
// eventTimeout(machine, idx) may settle the event machine's own stamp slot
// (slot = submitted, signalStampUpdate(1<<idx), return NULL) only when every
// guard holds; otherwise nothing is written and the native timeout runs.
// Tested path: TGLOrphan::evaluate / enter / leave, the production decision
// called by XE::wrapTGLOrphanTimeout / wrapTGLOrphanFinish, against a model of
// the exact 16.0.32 object layout with fake kernel addresses (reads outside a
// modelled region fail, as the kernel reader rejects them).
// Limits: the native getActiveContexts, signalStampUpdate, IOAccel locking,
// return-address capture and every hardware effect are modelled. Passing
// these cases does not establish that a settled stamp's work was destroyed on
// real hardware; that needs a live storm with TGLOrphanLive/TGLRecoveryLive.
#include "../WhateverXe/kern_tgl_orphan.hpp"
#include <array>
#include <cassert>
#include <cstdio>
#include <cstring>
#include <functional>
#include <vector>

using namespace TGLOrphan;

static constexpr uint64_t MinNs = 10000000000ULL; // 10 s, as in the reference logic
static constexpr uint64_t S = 1000000000ULL;

namespace {
struct Region { uint64_t base; std::vector<uint8_t> bytes; };
struct Model {
	std::vector<Region> regions;
	uint64_t clock {}, activeFn {}, activeCalls {};
	void *self {}, *active {}, *pending {};
	std::vector<std::pair<uint64_t,uint64_t>> signals;
	std::function<void()> during; // runs inside the decision, after the guard reads began
	unsigned stores {};
	uint8_t *at(uint64_t a, size_t n) {
		for (auto &r : regions)
			if (a >= r.base && a + n <= r.base + r.bytes.size()) return r.bytes.data() + (a - r.base);
		return nullptr;
	}
	uint64_t add(uint64_t base, size_t size) { regions.push_back({base, std::vector<uint8_t>(size)}); return base; }
	template<typename T> void put(uint64_t a, T v) { auto p = at(a, sizeof(T)); assert(p); memcpy(p, &v, sizeof(T)); }
	template<typename T> T get(uint64_t a) { T v {}; auto p = at(a, sizeof(T)); assert(p); memcpy(&v, p, sizeof(T)); return v; }
	template<typename T> bool rd(uint64_t a, T &v) { auto p = at(a, sizeof(T)); if (!p) return false; memcpy(&v, p, sizeof(T)); return true; }
	// Env interface used by the production template.
	bool u64(uint64_t a, uint64_t &v) { return rd(a, v); }
	bool u32(uint64_t a, uint32_t &v) { return rd(a, v); }
	bool u8(uint64_t a, uint8_t &v) { return rd(a, v); }
	uint64_t now() { return clock; }
	void *thread() { return self; }
	void activeContexts(uint64_t fn, uint64_t, uint32_t, void **a, void **p) {
		++activeCalls;
		if (during) { auto f = during; during = nullptr; f(); }
		if (fn != activeFn) return; // a different routine reports nothing
		*a = active; *p = pending;
	}
	void store32(uint64_t a, uint32_t v) { ++stores; put<uint32_t>(a, v); }
	void signal(uint64_t accel, uint64_t bits) { signals.push_back({accel, bits}); }
};

// One storm-shaped world: render index 16 stuck at submitted 100 / completed 97,
// LUT engine 0, ring idle, no owner on the hardware ports.
struct World {
	Model m;
	Table t {};
	Marks marks {};
	Gate gate {};
	Config c {};
	uint64_t indexResets[Indices] {};
	uint64_t base = 0xffffff7f80000000ULL;
	uint64_t machine, accel, stamps, slot, sched, vt, streamer, bar, ctxA, ctxB, chA, chB;
	int idx = 16;
	int thread1 = 0, thread2 = 0;
	World() {
		m.add(base + Off::LutSCI, 0x60);
		machine = m.add(0xffffff8000100000ULL, 0x104 + 64 * 24);
		accel = m.add(0xffffff8000200000ULL, 0x1300);
		stamps = m.add(0xffffff8000300000ULL, 64 * 8);
		slot = m.add(0xffffff8000400000ULL, 8);
		sched = m.add(0xffffff8000500000ULL, 0xD00);
		vt = m.add(0xffffff8000600000ULL, 0x200);
		streamer = m.add(0xffffff8000700000ULL, 0x60);
		bar = m.add(0xffffff8000800000ULL, 0x1CD000); // covers VECS1 ring base too
		ctxA = m.add(0xffffff8000900000ULL, 0x100);
		ctxB = m.add(0xffffff8000a00000ULL, 0x100);
		chA = m.add(0xffffff8000b00000ULL, 0x40);
		chB = m.add(0xffffff8000c00000ULL, 0x40);
		m.put(machine + 0x10, accel);
		m.put(machine + 0x28, stamps);
		m.put<uint32_t>(machine + 0x104 + idx * 24, 100);
		m.put(stamps + idx * 8, slot);
		m.put<uint32_t>(slot, 97);
		m.put<uint64_t>(accel + 0x1190, 0);          // no SCI, no simulation
		m.put<uint32_t>(accel + 0x11A0, 0);          // display stamps 0..3
		m.put<uint32_t>(accel + 0x11A4, 3);
		m.put(accel + 0x1250, sched);
		m.put<uint8_t>(base + Off::Lut + idx, 0);    // render engine
		m.put<uint8_t>(base + Off::LutSCI + idx, 5); // differs, to see the LUT choice
		m.put(sched, vt);
		m.activeFn = 0xffffff7f80038000ULL;          // the routine at vtable+0x198
		m.put(vt + 0x198, m.activeFn);
		m.put(sched + 0xCA0, streamer);
		m.put(accel + Off::AccelBar, bar);
		m.put<uint32_t>(bar + Off::RingBase[0] + 0x34, 0x2a0); // head == tail: idle
		m.put<uint32_t>(bar + Off::RingBase[0] + 0x30, 0x2a0);
		m.put(ctxA + 0xB8, chA);
		m.put(ctxB + 0xB8, chB);
		m.put<uint32_t>(chA + 0x20, 40);             // other contexts' stamps
		m.put<uint32_t>(chB + 0x20, 41);
		m.active = reinterpret_cast<void *>(ctxA);
		m.self = &thread1;
		// One successful reset 3 s into the episode, as in every recorded storm
		// (each native reason-6 timeout restarts the channel through
		// resetHardwareAndReplay -> wrapTGLRecovery).
		c = {base, false, m.activeFn, 3 * S, indexResets, false};
	}
	Decision at(uint64_t seconds) { m.clock = seconds * S; return evaluateExclusive(m, gate, t, marks, c, machine, idx); }
	// Three timeouts over 12 s: the third is the first eligible evaluation.
	Decision storm() { at(0); at(6); return at(12); }
	// store32 is the only write path of the decision.
	bool untouched() { return m.signals.empty() && m.stores == 0; }
};
}

static void episodes() {
	Table t {};
	// First observation starts an episode.
	assert(observe(t, 10, 3830, 3829, 0, MinNs) == 1);
	assert(t.current[10].timeouts == 1);
	// Same pair counts as the same episode.
	assert(observe(t, 10, 3830, 3829, 6000000000ULL, MinNs) == 2);
	assert(observe(t, 10, 3830, 3829, 12000000000ULL, MinNs) == 3);
	assert(isLoop(t.current[10], MinNs));
	// An unchanged completion with a growing submitted count is our own
	// post-reset submission (WEX bumps it once per restart cycle): the episode
	// continues, which is what makes the loop visible (2026-12-07 storm).
	assert(observe(t, 10, 3831, 3829, 18000000000ULL, MinNs) == 4);
	assert(t.logNext == 0 && t.loops == 0);
	assert(t.current[10].sent == 3831 && t.current[10].resumed == 1);
	// A real completion (done moves) closes the episode and logs it.
	assert(observe(t, 10, 3832, 3830, 24000000000ULL, MinNs) == 1);
	assert(t.logNext == 1);
	assert(t.loops == 1); // the closed episode was a loop (4 timeouts, 24 s)
	assert(t.log[0].idx == 10 && t.log[0].sent == 3831 && t.log[0].done == 3829);
	// A submission gap longer than one reset cycle is new work, not a resume.
	Table u {};
	assert(observe(u, 3, 5, 5, 0, MinNs) == 1);
	assert(observe(u, 3, 6, 5, ResetCycleNs + 1, MinNs) == 1);
	assert(u.logNext == 1 && u.loops == 0);
	// A lower submitted count is not a resume either.
	Table x {};
	assert(observe(x, 4, 9, 8, 0, MinNs) == 1);
	assert(observe(x, 4, 7, 8, 1000000000ULL, MinNs) == 1);
	assert(x.logNext == 1);
	// Indices are independent.
	Table v {};
	assert(observe(v, 0, 1, 0, 0, MinNs) == 1);
	assert(observe(v, 63, 9, 8, 0, MinNs) == 1);
	assert(observe(v, 0, 1, 0, 1000000000ULL, MinNs) == 2);
	assert(v.current[0].timeouts == 2 && v.current[63].timeouts == 1);
	// The log is a ring: more than LogSlots episodes keeps the newest ones.
	Table w {};
	for (unsigned i = 0; i < LogSlots + 3; ++i) {
		// `done` moves too, so this is a real completion and never a resume.
		observe(w, 1, 100 + i, 50 + i, 0, MinNs);        // starts episode i
		observe(w, 1, 101 + i, 51 + i, 10, MinNs);       // closes it
	}
	assert(w.logNext == LogSlots + 3);
	const auto &newest = w.log[(w.logNext - 1) % LogSlots];
	// The logged entry keeps the pair that closed the episode (the first
	// observation of that pair), which is the one the loop is stuck on.
	assert(newest.sent == 100 + LogSlots + 2 && newest.done == 50 + LogSlots + 2);
	assert(newest.timeouts == 2);   // two observations of the same stuck work
	// A stale episode does not lend its elapsed time to a later one: a quiet
	// gap longer than one reset cycle restarts the episode, so an identical
	// pair seen hours later cannot read as "stuck" on its first repeats.
	Table y {};
	assert(observe(y, 7, 40, 39, 0, MinNs) == 1);
	assert(observe(y, 7, 40, 39, 3600000000000ULL, MinNs) == 1);   // 1 h later
	assert(y.current[7].first == 3600000000000ULL);
	assert(!isLoop(y.current[7], MinNs));
	assert(y.logNext == 1);                                        // old one closed
	// isLoop requires both timeouts and elapsed time.
	Episode e {0, 9999999999ULL, 1, 2, 1, 3, 0};
	assert(!isLoop(e, MinNs));
	e.last = MinNs;
	assert(isLoop(e, MinNs));
	e.timeouts = 2;
	assert(!isLoop(e, MinNs));
}

static void guardTable() {
	// Guards: the completion requires every condition; each violation maps to
	// its own reason bit and never completes.
	Guards g {};
	assert(!complete(g));
	assert(reason(g) != 0);
	g.armed = g.stuck = g.gapOK = g.streamer = g.ringIdle = g.resetSeen = true;
	assert(complete(g) && reason(g) == 0);
	auto fails = [&](auto set, uint64_t bit) { Guards x = g; set(x); return reason(x) == bit && !complete(x); };
	assert(fails([](Guards &x) { x.armed = false; }, ArmedOff));
	assert(fails([](Guards &x) { x.stuck = false; }, Young));
	assert(fails([](Guards &x) { x.gapOK = false; }, Gap));
	assert(fails([](Guards &x) { x.display = true; }, Display));
	assert(fails([](Guards &x) { x.sim = true; }, Sim));
	assert(fails([](Guards &x) { x.streamer = false; }, NoStreamer));
	assert(fails([](Guards &x) { x.owner = true; }, Owner));
	assert(fails([](Guards &x) { x.ownerUnknown = true; }, OwnerUnknown));
	assert(fails([](Guards &x) { x.resetSeen = false; }, NoReset));
	assert(fails([](Guards &x) { x.stormOff = true; }, StormOff));
	{ Guards x = g; x.stormOff = true; x.teardownExempt = true; assert(complete(x)); }
	{ Guards x = g; x.resetSeen = false; x.teardownExempt = true; assert(complete(x)); }
	assert(fails([](Guards &x) { x.ringIdle = false; }, RingBusy));
	assert(fails([](Guards &x) { x.ringUnreadable = true; }, RingUnreadable));
	// Ring idle matches the native masked comparison.
	assert(ringIdle(0x2a0, 0x2a0));
	assert(ringIdle(0x2000, 0x2000));
	assert(!ringIdle(0x1000, 0x2a0));
	assert(!ringIdle(0x2a4, 0x2a0));
	assert(ringIdle(0x2a2, 0x2a4));      // low bits masked, same offset
	// Teardown sites: the three verified callers and their context offsets.
	assert(siteIndex(0x6956F) == 0 && siteIndex(0x56AD) == 1 && siteIndex(0x2F25F) == 2);
	assert(siteIndex(0x6956E) == -1 && siteIndex(0) == -1);
	assert(Sites[0].hwOffset[0] == 0x1298 && Sites[1].hwOffset[0] == 0x1128);
	assert(Sites[2].hwOffset[0] == 0x6A8 && Sites[2].hwOffset[1] == 0x6B0);
	// A teardown mark only excuses the contexts it is destroying.
	Mark mark {};
	int dummy1 = 0, dummy2 = 0;
	mark.hwctx[0] = &dummy1; mark.hwctx[1] = nullptr;
	assert(dyingContext(&mark, &dummy1));
	assert(!dyingContext(&mark, &dummy2));
	assert(!dyingContext(nullptr, &dummy1));
	assert(!dyingContext(&mark, nullptr));
	// Owner blocks unless the owning context is the one being torn down.
	assert(ownerBlocks(true, false));
	assert(!ownerBlocks(true, true));
	assert(!ownerBlocks(false, false));
	assert(!ownerBlocks(false, true));
}

// Installer anchors: the audited RIP-relative LEAs resolve to the LUTs the
// decision reads (independent values: anchor audit 2026-11-13 lists the
// targets 0xa0280 / 0xa0290), and the scheduler load uses accel+0x1250.
static void anchors() {
	assert(ripTarget(TimeoutAnchors[0]) == 0xA0280 && Off::LutSCI == 0xA0280);
	assert(ripTarget(TimeoutAnchors[1]) == 0xA0290 && Off::Lut == 0xA0290);
	assert(TimeoutAnchors[2].bytes[3] == 0x50 && TimeoutAnchors[2].bytes[4] == 0x12 && Off::AccelScheduler == 0x1250);
	for (auto &a : TimeoutAnchors) assert(a.offset > TimeoutEntry && a.offset < TimeoutEntry + 0x200);
	std::vector<uint8_t> image(0x16000);
	for (auto &a : TimeoutAnchors) memcpy(image.data() + a.offset, a.bytes, a.length);
	auto read = [&](uint32_t o, uint8_t &b) { if (o >= image.size()) return false; b = image[o]; return true; };
	assert(anchorsMatch(read));
	for (auto &a : TimeoutAnchors)
		for (unsigned i = 0; i < a.length; ++i) {  // any drifted byte refuses installation
			image[a.offset + i] ^= 1;
			assert(!anchorsMatch(read));
			image[a.offset + i] ^= 1;
		}
	assert(!anchorsMatch([](uint32_t, uint8_t &) { return false; }));
}

// Production decision against the modelled object graph.
static void production() {
	{ // Positive storm case: settles only on the third timeout after >= 10 s.
		World w;
		auto d = w.at(0);
		assert(!d.complete && (d.reason & Young) && w.untouched());
		d = w.at(6);
		assert(!d.complete && (d.reason & Young) && w.untouched());
		d = w.at(12);
		assert(d.complete && d.reason == 0);
		assert(w.m.get<uint32_t>(w.slot) == 100);
		assert(w.m.signals.size() == 1 && w.m.signals[0].first == w.accel && w.m.signals[0].second == (1ULL << 16));
		assert(w.t.completions == 1 && w.t.lastReason == 0);
	}
	{ // Three timeouts inside 10 s are not enough.
		World w;
		w.at(0); w.at(4);
		auto d = w.at(9);
		assert(!d.complete && d.reason == Young && w.untouched());
	}
	{ // A moving completion is a new episode, not a loop.
		World w;
		w.at(0); w.at(6);
		w.m.put<uint32_t>(w.slot, 98);
		auto d = w.at(12);
		assert(!d.complete && (d.reason & Young));
		assert(w.m.get<uint32_t>(w.slot) == 98 && w.m.signals.empty());
	}
	// Each guard reached through the production path; nothing is written.
	auto blocked = [](void (*set)(World &), uint64_t bit) {
		World w; set(w);
		auto d = w.storm();
		return !d.complete && (d.reason & bit) && w.untouched() && w.t.completions == 0;
	};
	assert(blocked([](World &w) { w.c.killSwitch = true; }, ArmedOff));
	assert(blocked([](World &w) { w.c.accelBase = 0; }, ArmedOff));
	assert(blocked([](World &w) { w.m.put<uint32_t>(w.slot, 100); }, Gap));
	assert(blocked([](World &w) { w.m.put<uint32_t>(w.slot, 101); }, Gap));
	assert(blocked([](World &w) { w.m.put<uint32_t>(w.accel + 0x11A4, 16); }, Display));
	assert(blocked([](World &w) { w.m.put<uint64_t>(w.accel + 0x1190, 0x20); }, Sim));
	assert(blocked([](World &w) { w.m.put<uint64_t>(w.accel + 0x1250, 0); }, NoStreamer));
	assert(blocked([](World &w) { w.m.put<uint8_t>(w.base + Off::Lut + 16, 8); }, NoStreamer));
	assert(blocked([](World &w) { w.m.put<uint64_t>(w.sched + 0xCA0, 0); }, NoStreamer));
	{ // Known owner plus an observed reset and an idle ring: settle, because
	  // the reset consumed the owner's queued work (2026-12-04 16:19 storm).
		World w; w.m.put<uint32_t>(w.chA + 0x20, 16);
		auto d = w.storm();
		assert(d.complete && !w.untouched());
	}
	{ // Same owner without a reset inside the episode stays blocked.
		World w; w.m.put<uint32_t>(w.chA + 0x20, 16); w.c.lastResetNs = 0;
		auto d = w.storm();
		assert(!d.complete && (d.reason & Owner) && w.untouched());
	}
	{ // Pending owner settles the same way when the reset linkage holds.
		World w; w.m.pending = reinterpret_cast<void *>(w.ctxB);
		w.m.put<uint32_t>(w.chB + 0x20, 16);
		auto d = w.storm();
		assert(d.complete && !w.untouched());
	}
	assert(blocked([](World &w) { w.m.put<uint32_t>(w.bar + Off::RingBase[0] + 0x34, 0x1000); }, RingBusy));
	assert(blocked([](World &w) { w.m.put<uint64_t>(w.accel + Off::AccelBar, 0); }, RingUnreadable));
	{ // A busy ring keeps a known owner blocked even with the reset linkage.
		World w; w.m.put<uint32_t>(w.chA + 0x20, 16);
		w.m.put<uint32_t>(w.bar + Off::RingBase[0] + 0x34, 0x1000);
		auto d = w.storm();
		assert(!d.complete && (d.reason & Owner) && (d.reason & RingBusy) && w.untouched());
	}
	// Owner unknown is not "no owner": an unreadable getActiveContexts hop, a
	// vtable slot that is not the solved getActiveContexts, or an unreadable
	// context/channel must block (docs §6: "no active or pending context owns
	// the index" is a proven fact, not a default).
	assert(blocked([](World &w) { w.m.put<uint64_t>(w.vt + 0x198, 0); }, OwnerUnknown));
	assert(blocked([](World &w) { w.m.put<uint64_t>(w.sched, 0); }, OwnerUnknown));
	assert(blocked([](World &w) { w.m.put<uint64_t>(w.vt + 0x198, 0xffffff7f80039000ULL); }, OwnerUnknown));
	assert(blocked([](World &w) { w.c.activeContexts = 0; }, OwnerUnknown));
	assert(blocked([](World &w) { w.m.put<uint64_t>(w.ctxA + 0xB8, 0); }, OwnerUnknown));
	assert(blocked([](World &w) { w.m.put<uint64_t>(w.ctxA + 0xB8, 0x1000); }, OwnerUnknown));
	assert(blocked([](World &w) { w.m.pending = reinterpret_cast<void *>(0xffffff8000e00000ULL); }, OwnerUnknown));
	{ // Both ports empty is a readable "no owner" and still admits.
		World w;
		w.m.active = nullptr;
		assert(w.storm().complete);
	}
	{ // Native returned NULL twice for this stuck episode (GPURestartSkipped
	  // "no channel associated"): settle without a reset (2026-12-18 10:05).
		World w; w.c.lastResetNs = 0; w.m.clock = 0;
		w.at(0); w.at(6);
		noteNativeNull(w.t, w.idx, 7 * S);
		auto d = w.at(12);
		assert(!d.complete && (d.reason & NoReset) && w.untouched());   // one is not enough
		noteNativeNull(w.t, w.idx, 13 * S);
		d = w.at(18);
		assert(d.complete && d.reason == 0 && w.t.completions == 1);
	}
	{ // Two native NULLs settle even while the episode is still Young (two
	  // timeouts, far below the 3-timeout loop threshold): a storm over many
	  // indices cannot wait for three timeouts per index (2026-12-18 15:38:
	  // 14 indices in rotation; the 2.5-minute path lost to the watchdog).
		World w; w.c.lastResetNs = 0; w.m.clock = 0;
		w.at(0); noteNativeNull(w.t, w.idx, 1 * S); noteNativeNull(w.t, w.idx, 2 * S);
		auto d = w.at(6);
		assert(d.complete && d.reason == 0 && w.t.completions == 1);
	}
	{ // One native NULL still leaves the episode Young and blocked.
		World w; w.c.lastResetNs = 0; w.m.clock = 0;
		w.at(0); noteNativeNull(w.t, w.idx, 1 * S);
		auto d = w.at(6);
		assert(!d.complete && (d.reason & Young) && w.untouched());
	}
	{ // A new stuck pair resets the native-NULL evidence of the old episode.
		World w; w.c.lastResetNs = 0; w.m.clock = 0;
		w.at(0); w.at(6);
		noteNativeNull(w.t, w.idx, 7 * S);
		noteNativeNull(w.t, w.idx, 8 * S);
		w.m.put<uint32_t>(w.slot, 98);          // new completion value: new episode
		w.at(12);
		auto d = w.at(18);
		assert(!d.complete && (d.reason & Young) && w.untouched());
	}
	{ // native-NULL evidence still needs an idle ring / known owner.
		World w; w.c.lastResetNs = 0; w.m.clock = 0;
		w.at(0); w.at(6);
		noteNativeNull(w.t, w.idx, 7 * S);
		noteNativeNull(w.t, w.idx, 8 * S);
		w.m.put<uint32_t>(w.bar + Off::RingBase[0] + 0x34, 0x1000);
		auto d = w.at(12);
		assert(!d.complete && (d.reason & RingBusy) && w.untouched());
	}
	// The documented premise "the reset destroyed the work" (§6) needs a reset:
	// a stamp that is merely waiting (dependency, parked queue, display off)
	// with no reset in its episode must not be settled.
	assert(blocked([](World &w) { w.c.lastResetNs = 0; }, NoReset));
	{ // A reset before the episode began did not destroy this submission.
		World w;
		w.m.clock = 0;
		w.c.lastResetNs = 0;
		w.at(5); w.at(11);
		w.c.lastResetNs = 2 * S;
		auto d = w.at(17);
		assert(!d.complete && d.reason == NoReset && w.untouched());
		w.c.lastResetNs = 18 * S;                    // not yet happened at t=17 s
		d = w.at(17);
		assert(!d.complete && (d.reason & NoReset));
		w.c.lastResetNs = 5 * S;                     // exactly at the first timeout
		assert(w.at(18).complete);
	}
	{ // The reset of this very channel may precede the episode: WEX recovery
	  // increments the affected index's submitted count and submits a stamp,
	  // so a stamp that then never arrives (§8.6: target 0xcc54, observed
	  // 0xcc4a) starts a new (submitted, completed) pair after the reset.
		World w;
		w.c.lastResetNs = 0;
		w.indexResets[16] = 1 * S;                   // reset of idx 16's channel
		w.at(4); w.at(10);
		assert(w.at(16).complete);
		World late;                                  // more than 10 s before the episode
		late.c.lastResetNs = 0;
		late.indexResets[16] = 1 * S;
		late.at(12); late.at(18);
		auto d = late.at(24);
		assert(!d.complete && d.reason == NoReset);
		World other;                                 // another channel's reset does not count
		other.c.lastResetNs = 0;
		other.indexResets[17] = 1 * S;
		other.at(4); other.at(10);
		d = other.at(16);
		assert(!d.complete && d.reason == NoReset);
		World none;                                  // no per-index table: global rule only
		none.c.lastResetNs = 0;
		none.c.indexResetNs = nullptr;
		none.at(4); none.at(10);
		assert(none.at(16).reason == NoReset);
	}
	{ // The SCI flag selects the SCI LUT: engine byte 5 resolves streamer slot 5.
		World w;
		w.m.put<uint64_t>(w.accel + 0x1190, 0x8000);
		auto d = w.storm();
		assert(!d.complete && (d.reason & NoStreamer) && w.t.typeSeen == 5);
		w.m.put(w.sched + 0xCA0 + 8 * 5, w.streamer);
		d = w.at(13);
		assert(d.complete);
	}
	{ // Unreadable event-machine hops never reach a decision.
		World w;
		w.m.put<uint64_t>(w.stamps + 16 * 8, 0);
		auto d = w.storm();
		assert(!d.complete && w.t.invalidIdx == 3 && w.untouched());
	}
	{ // Audit: an unresolved streamer is not a busy ring (the ring was never
	  // read), and an unreadable event-machine hop is UnusableIdx, not
	  // NoStreamer (the LUT/streamer were never reached).
		World w;
		w.m.put<uint64_t>(w.accel + 0x1250, 0);
		auto d = w.storm();
		assert((d.reason & NoStreamer) && (d.reason & RingUnreadable) && !(d.reason & RingBusy));
		assert(w.t.lastReason == d.reason);
		World v;
		v.m.put<uint64_t>(v.stamps + 16 * 8, 0);
		d = v.storm();
		assert(d.reason == UnusableIdx && v.t.lastReason == UnusableIdx);
	}
	{ // Indices outside the 64-entry stamp set go native without accounting.
		World w;
		w.idx = 64;
		assert(!w.at(0).complete && w.t.calls == 0);
		w.idx = -1;
		assert(!w.at(0).complete && w.t.calls == 0);
	}
}

// Between the guard reads and the write the GPU or another thread can move
// the slot or submit more work; the write must then not happen (a stale
// `submitted` written over a newer completion would regress the stamp).
static void races() {
	auto raced = [](void (*mutate)(World &)) {
		World w;
		w.at(0); w.at(6);
		w.m.during = [&w, mutate] { mutate(w); };
		auto d = w.at(12);
		return !d.complete && (d.reason & Changed) && w.untouched() && w.t.completions == 0;
	};
	assert(raced([](World &w) { w.m.put<uint32_t>(w.slot, 98); }));                 // partial progress
	assert(raced([](World &w) { w.m.put<uint32_t>(w.slot, 100); }));                // completed meanwhile
	assert(raced([](World &w) { w.m.put<uint32_t>(w.machine + 0x104 + 16 * 24, 101); })); // new submission
	assert(raced([](World &w) { w.m.put<uint64_t>(w.stamps + 16 * 8, w.slot + 4); }));    // slot pointer moved
	{ // An unrelated index changing does not matter.
		World w;
		w.at(0); w.at(6);
		w.m.during = [&w] { w.m.put<uint32_t>(w.machine + 0x104 + 17 * 24, 5); };
		assert(w.at(12).complete);
	}
	{ // A concurrent evaluation while the table is held goes native, untouched.
		World w;
		w.at(0); w.at(6);
		Decision inner {};
		Table before {};
		w.m.during = [&] {
			memcpy(&before, &w.t, sizeof(Table));
			inner = evaluateExclusive(w.m, w.gate, w.t, w.marks, w.c, w.machine, 16);
		};
		auto d = w.at(12);
		assert(!inner.complete && inner.reason == Contended);
		assert(d.complete && w.m.stores == 1 && w.m.signals.size() == 1);
		assert(before.calls == w.t.calls && before.current[16].timeouts == w.t.current[16].timeouts);
		assert(w.gate.busy == 0);
		assert(evaluateExclusive(w.m, w.gate, w.t, w.marks, w.c, w.machine, 16).reason != Contended);
	}
}

static void teardown() {
	{ // The marked teardown thread may settle the stamp of the context it destroys.
		World w;
		w.m.put<uint32_t>(w.slot, 99);                 // one behind, as in #44 Fix 2's actuation
		w.m.put<uint32_t>(w.chA + 0x20, 16);           // active context owns idx 16
		uint64_t object = w.m.add(0xffffff8000d00000ULL, 0x1300);
		w.m.put(object + 0x1298, w.ctxA);              // GL contextStop holds ctxA
		void *event = reinterpret_cast<void *>(object + 0x5D0);
		Mark *mine = enter(w.m, w.marks, w.base, w.base + 0x6956F, event);
		assert(mine && mine->thread == &w.thread1 && mine->hwctx[0] == reinterpret_cast<void *>(w.ctxA));
		auto d = w.storm();
		assert(d.complete && w.m.get<uint32_t>(w.slot) == 100);
		leave(mine);
		assert(w.marks.m[0].thread == nullptr && w.marks.m[0].hwctx[0] == nullptr);
	}
	{ // The teardown exemption does not need a reset (C class: no recovery ran),
	  // but a teardown thread without an owning dying context is case B and does.
		World w;
		w.c.lastResetNs = 0;
		w.m.put<uint32_t>(w.slot, 98);
		w.m.put<uint32_t>(w.chA + 0x20, 16);
		uint64_t object = w.m.add(0xffffff8000d00000ULL, 0x1300);
		w.m.put(object + 0x1298, w.ctxA);
		Mark *mine = enter(w.m, w.marks, w.base, w.base + 0x6956F, reinterpret_cast<void *>(object + 0x5D0));
		assert(w.storm().complete);
		leave(mine);
		World v;
		v.c.lastResetNs = 0;
		uint64_t o2 = v.m.add(0xffffff8000d00000ULL, 0x1300);
		v.m.put(o2 + 0x1298, v.ctxB);                  // destroying B; nobody owns idx 16
		mine = enter(v.m, v.marks, v.base, v.base + 0x6956F, reinterpret_cast<void *>(o2 + 0x5D0));
		auto d = v.storm();
		assert(!d.complete && d.reason == NoReset && v.untouched());
		leave(mine);
	}
	{ // The exemption keeps the reference bound 1..2 (#44 Fix 2, the source of
	  // v10.3): the v10.1 widening was derived from storm (case B) data only. A
	  // dying context with more stamps outstanding may still have work in flight.
		World w;
		w.m.put<uint32_t>(w.chA + 0x20, 16);           // slot 97, submitted 100: gap 3
		uint64_t object = w.m.add(0xffffff8000d00000ULL, 0x1300);
		w.m.put(object + 0x1298, w.ctxA);
		Mark *mine = enter(w.m, w.marks, w.base, w.base + 0x6956F, reinterpret_cast<void *>(object + 0x5D0));
		auto d = w.storm();
		assert(!d.complete && (d.reason & Gap) && w.untouched());
		leave(mine);
		World v;                                       // same gap without an owner: case B
		assert(v.storm().complete);
	}
	{ // -wex-no-orphan-storm keeps only the teardown exemption.
		World w;
		w.c.stormOff = true;
		w.m.put<uint32_t>(w.slot, 99);
		w.m.put<uint32_t>(w.chA + 0x20, 16);
		uint64_t object = w.m.add(0xffffff8000d00000ULL, 0x1300);
		w.m.put(object + 0x1298, w.ctxA);
		Mark *mine = enter(w.m, w.marks, w.base, w.base + 0x6956F, reinterpret_cast<void *>(object + 0x5D0));
		assert(w.storm().complete);
		leave(mine);
		World v;
		v.c.stormOff = true;
		auto d = v.storm();
		assert(!d.complete && d.reason == StormOff && v.untouched());
	}
	{ // Another thread gains nothing from someone else's mark.
		World w;
		w.c.lastResetNs = 0;      // isolate the marker path from the reset branch
		w.m.put<uint32_t>(w.chA + 0x20, 16);
		uint64_t object = w.m.add(0xffffff8000d00000ULL, 0x1300);
		w.m.put(object + 0x1298, w.ctxA);
		Mark *mine = enter(w.m, w.marks, w.base, w.base + 0x6956F, reinterpret_cast<void *>(object + 0x5D0));
		assert(mine);
		w.m.self = &w.thread2;
		auto d = w.storm();
		assert(!d.complete && (d.reason & Owner) && w.untouched());
		w.m.self = &w.thread1;
		leave(mine);
	}
	{ // The teardown excuses only its own contexts, not another owner.
		World w;
		w.c.lastResetNs = 0;      // isolate the marker path from the reset branch
		w.m.put<uint32_t>(w.chA + 0x20, 16);
		uint64_t object = w.m.add(0xffffff8000d00000ULL, 0x1300);
		w.m.put(object + 0x1298, w.ctxB);              // destroying B, A owns idx
		Mark *mine = enter(w.m, w.marks, w.base, w.base + 0x6956F, reinterpret_cast<void *>(object + 0x5D0));
		auto d = w.storm();
		assert(!d.complete && (d.reason & Owner) && w.untouched());
		leave(mine);
	}
	{ // Command-queue site: both hardware-context slots are captured.
		World w;
		uint64_t object = w.m.add(0xffffff8000d00000ULL, 0x800);
		w.m.put(object + 0x6A8, w.ctxA);
		w.m.put(object + 0x6B0, w.ctxB);
		Mark *mine = enter(w.m, w.marks, w.base, w.base + 0x2F25F, reinterpret_cast<void *>(object + 0x5C8));
		assert(mine && mine->hwctx[0] == reinterpret_cast<void *>(w.ctxA) && mine->hwctx[1] == reinterpret_cast<void *>(w.ctxB));
		leave(mine);
	}
	{ // Non-teardown callers, a missing base and a full table leave no mark.
		World w;
		int ev = 0;
		assert(!enter(w.m, w.marks, w.base, w.base + 0x6956E, &ev));
		assert(!enter(w.m, w.marks, w.base, w.base - 1, &ev));
		assert(!enter(w.m, w.marks, 0, w.base + 0x6956F, &ev));
		assert(!enter(w.m, w.marks, w.base, w.base + 0x6956F, nullptr));
		int threads[17] {};
		uint64_t object = w.m.add(0xffffff8000d00000ULL, 0x1300);
		Mark *held[16] {};
		for (unsigned i = 0; i < 16; ++i) {
			w.m.self = &threads[i];
			held[i] = enter(w.m, w.marks, w.base, w.base + 0x6956F, reinterpret_cast<void *>(object + 0x5D0));
			assert(held[i]);
		}
		w.m.self = &threads[16];
		assert(!enter(w.m, w.marks, w.base, w.base + 0x6956F, reinterpret_cast<void *>(object + 0x5D0)));
		for (auto *h : held) leave(h);
		assert(enter(w.m, w.marks, w.base, w.base + 0x6956F, reinterpret_cast<void *>(object + 0x5D0)));
	}
}


// Round 3: every completion is attributed (storm vs teardown, and the port of
// the dying owner), and the slot is re-read for 60 s afterwards. A later
// value below the written one is the hardware signal that settled work was
// retained and executed (the B-class verdict's "re-executed" criterion).
static void settled() {
	{ // Storm completion: attributed to B, no regression while the slot holds.
		World w;
		assert(w.storm().complete);
		assert(w.t.completions == 1 && w.t.stormCompletions == 1 && w.t.teardownCompletions == 0);
		const Settled &r = w.t.settled[0];
		assert(w.t.settledNext == 1 && r.ns == 12 * S && r.idx == 16 && r.written == 100 && r.doneBefore == 97);
		assert(r.kind == KindStorm && r.slot == w.slot && r.stamps == w.stamps && r.lowest == 100);
		w.m.clock = 20 * S;
		sampleExclusive(w.m, w.gate, w.t, w.machine);
		assert(r.samples >= 1 && !r.regressed && !w.t.regressions && w.t.samples >= 1);
		// The GPU later writes older stamps: retained work executed.
		w.m.put<uint32_t>(w.slot, 98);
		w.m.clock = 25 * S;
		sampleExclusive(w.m, w.gate, w.t, w.machine);
		assert(r.regressed == 1 && r.firstRegressionNs == 25 * S && r.lowest == 98 && w.t.regressions == 1);
		w.m.put<uint32_t>(w.slot, 99);
		w.m.clock = 26 * S;
		sampleExclusive(w.m, w.gate, w.t, w.machine);
		assert(r.regressed == 2 && r.firstRegressionNs == 25 * S && r.lowest == 98 && w.t.regressions == 1);
		// The timeout path samples too (under its own gate acquisition).
		w.m.put<uint32_t>(w.slot, 97);
		w.m.clock = 27 * S;
		evaluateExclusive(w.m, w.gate, w.t, w.marks, w.c, w.machine, 5);
		assert(r.regressed == 3 && r.lowest == 97 && w.t.regressions == 1);
		// A busy gate skips the sample, never waits.
		const uint64_t before = w.t.samples;
		w.gate.busy = 1;
		w.m.clock = 28 * S;
		sampleExclusive(w.m, w.gate, w.t, w.machine);
		assert(w.t.samples == before && w.gate.busy == 1);
		w.gate.busy = 0;
		// Window over: the record stops sampling and later values are ignored.
		w.m.put<uint32_t>(w.slot, 90);
		w.m.clock = (12 + 61) * S;
		evaluateExclusive(w.m, w.gate, w.t, w.marks, w.c, w.machine, 5);
		assert(r.slot == 0 && r.regressed == 3 && r.lowest == 97);
	}
	{ // Nothing settled: the finishEvent path does not touch the gate.
		World w;
		w.gate.busy = 1;
		w.m.clock = 5 * S;
		sampleExclusive(w.m, w.gate, w.t, w.machine);
		assert(w.gate.busy == 1 && !w.t.samples);
	}
	{ // The index was reused or reset (submitted count fell below the written
	  // stamp): the record ends without counting the new owner's low values.
		World w;
		assert(w.storm().complete);
		w.m.put<uint32_t>(w.machine + 0x104 + 16 * 24, 3);
		w.m.put<uint32_t>(w.slot, 1);
		w.m.clock = 20 * S;
		sampleExclusive(w.m, w.gate, w.t, w.machine);
		assert(w.t.settled[0].slot == 0 && !w.t.settled[0].regressed && !w.t.regressions);
	}
	{ // A different slot pointer for the index also ends the record.
		World w;
		assert(w.storm().complete);
		uint64_t other = w.m.add(0xffffff8000e00000ULL, 8);
		w.m.put(w.stamps + 16 * 8, other);
		w.m.clock = 20 * S;
		sampleExclusive(w.m, w.gate, w.t, w.machine);
		assert(w.t.settled[0].slot == 0 && !w.t.regressions);
	}
	{ // Another event machine (different stamp table) leaves the record alone.
		World w;
		assert(w.storm().complete);
		uint64_t m2 = w.m.add(0xffffff8000f00000ULL, 0x104 + 64 * 24);
		uint64_t s2 = w.m.add(0xffffff8001000000ULL, 64 * 8);
		w.m.put(m2 + 0x28, s2);
		w.m.put<uint32_t>(w.slot, 50);
		const uint32_t seen = w.t.settled[0].samples;    // the completing call sampled once
		w.m.clock = 20 * S;
		sampleExclusive(w.m, w.gate, w.t, m2);
		assert(w.t.settled[0].slot == w.slot && w.t.settled[0].samples == seen && !w.t.regressions);
	}
	{ // Stamps compare modulo 2^32: a forward wrap is not a regression.
		World w;
		w.m.put<uint32_t>(w.machine + 0x104 + 16 * 24, 0xFFFFFFFEU);
		w.m.put<uint32_t>(w.slot, 0xFFFFFFFBU);
		assert(w.storm().complete && w.t.settled[0].written == 0xFFFFFFFEU);
		const uint32_t seen = w.t.settled[0].samples;
		w.m.put<uint32_t>(w.machine + 0x104 + 16 * 24, 2);
		w.m.put<uint32_t>(w.slot, 1);
		w.m.clock = 20 * S;
		sampleExclusive(w.m, w.gate, w.t, w.machine);
		assert(w.t.settled[0].samples == seen + 1 && !w.t.settled[0].regressed && !w.t.regressions);
	}
	{ // Teardown completions are attributed to C with the dying owner's port.
		World w;
		w.m.put<uint32_t>(w.slot, 99);
		w.m.put<uint32_t>(w.chA + 0x20, 16);           // the active (dying) context owns idx 16
		uint64_t object = w.m.add(0xffffff8000d00000ULL, 0x1300);
		w.m.put(object + 0x1298, w.ctxA);
		Mark *mine = enter(w.m, w.marks, w.base, w.base + 0x6956F, reinterpret_cast<void *>(object + 0x5D0));
		assert(w.storm().complete);
		leave(mine);
		assert(w.t.teardownCompletions == 1 && !w.t.stormCompletions && w.t.settled[0].kind == KindTeardownActive);
		World v;                                       // the dying owner sits in the pending port
		v.m.put<uint32_t>(v.slot, 99);
		v.m.put<uint32_t>(v.chA + 0x20, 16);
		v.m.active = nullptr;
		v.m.pending = reinterpret_cast<void *>(v.ctxA);
		uint64_t o2 = v.m.add(0xffffff8000d00000ULL, 0x1300);
		v.m.put(o2 + 0x1298, v.ctxA);
		mine = enter(v.m, v.marks, v.base, v.base + 0x6956F, reinterpret_cast<void *>(o2 + 0x5D0));
		assert(v.storm().complete);
		leave(mine);
		assert(v.t.teardownCompletions == 1 && v.t.settled[0].kind == KindTeardownPending);
	}
	{ // The ring of records keeps the newest eight.
		World w;
		for (unsigned i = 0; i < SettledSlots + 2; ++i) {
			w.t.current[16] = {};
			w.m.put<uint32_t>(w.machine + 0x104 + 16 * 24, 100 + i);
			w.m.put<uint32_t>(w.slot, 97 + i);
			const uint64_t t0 = 100 * i;
			w.c.lastResetNs = (t0 + 3) * S;
			w.at(t0); w.at(t0 + 6);
			assert(w.at(t0 + 12).complete);
		}
		assert(w.t.settledNext == SettledSlots + 2 && w.t.settled[0].written == 100 + SettledSlots);
		assert(w.t.settled[1].written == 101 + SettledSlots && w.t.settled[2].written == 102);
	}
}

int main() {
	episodes();
	guardTable();
	anchors();
	production();
	races();
	teardown();
	settled();
	// Teardown-site verification: a synthetic image with a correct call at
	// RL-5 and movl $reason,%edx at RL-10 passes; every drift refuses.
	static std::array<uint8_t,0x70000> img {};
	auto put=[&](uint32_t off,std::initializer_list<uint8_t> bytes){uint32_t i=off;for(auto b:bytes)img[i++]=b;};
	auto readImg=[](void *ctx,uint64_t off,uint8_t &v)->bool{
		v=static_cast<std::array<uint8_t,0x70000> *>(ctx)->at(off);return true;};
	for (const auto &c:TGLOrphan::SiteCalls) {
		put(c.ra-10,{0xBA,static_cast<uint8_t>(c.reasonImm),0,0,0});
		const int32_t rel=static_cast<int32_t>(0x15E90)-(static_cast<int32_t>(c.ra));
		put(c.ra-5,{0xE8,static_cast<uint8_t>(rel),static_cast<uint8_t>(rel>>8),
			static_cast<uint8_t>(rel>>16),static_cast<uint8_t>(rel>>24)});
		assert(TGLOrphan::verifySite(c,0x15E90,readImg,&img));
	}
	// wrong immediate refuses
	img[SiteCalls[0].ra-9]=0x42;
	assert(!TGLOrphan::verifySite(SiteCalls[0],0x15E90,readImg,&img));
	img[SiteCalls[0].ra-9]=0x41;
	// wrong opcode refuses
	const uint32_t ridx=SiteCalls[1].ra-5;
	img[ridx]=0x90;
	assert(!TGLOrphan::verifySite(SiteCalls[1],0x15E90,readImg,&img));
	img[ridx]=0xE8;
	assert(TGLOrphan::verifySite(SiteCalls[1],0x15E90,readImg,&img));
	// A call whose displacement lands anywhere but finishEvent refuses: one
	// byte off, and a call that targets the timeout routine instead.
	for (const auto &c:SiteCalls) {
		img[c.ra-4]^=1;
		assert(!TGLOrphan::verifySite(c,0x15E90,readImg,&img));
		img[c.ra-4]^=1;
		assert(!TGLOrphan::verifySite(c,0x15F22,readImg,&img));
	}
	// The immediate is a full 32-bit 0x41/0x42: a non-zero upper byte
	// (e.g. 0x141) is a different instruction stream and refuses.
	for (unsigned b=2;b<5;++b) {
		img[SiteCalls[2].ra-10+b]=1;
		assert(!TGLOrphan::verifySite(SiteCalls[2],0x15E90,readImg,&img));
		img[SiteCalls[2].ra-10+b]=0;
	}
	// A byte that cannot be read refuses, even when the value left in the
	// output would have matched.
	struct Failing { std::array<uint8_t,0x70000> *img;uint64_t failAt; };
	auto failingRead=[](void *ctx,uint64_t off,uint8_t &v)->bool{
		auto *f=static_cast<Failing *>(ctx);v=f->img->at(off);return off!=f->failAt;};
	for (const auto &c:SiteCalls) for (uint32_t back=1;back<=10;++back) {
		Failing f {&img,c.ra-back};
		assert(!TGLOrphan::verifySite(c,0x15E90,failingRead,&f));
	}
	for (const auto &c:SiteCalls) assert(TGLOrphan::verifySite(c,0x15E90,readImg,&img));
	printf("TGLOrphan logic: all cases passed\n");
	return 0;
}
