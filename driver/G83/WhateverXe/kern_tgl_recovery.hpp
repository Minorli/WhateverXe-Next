// Exact TGL donor layout, with single-pass reset and bounded completion.
// The caller must qualify the binary and select host scheduler 5 first.
#ifndef kern_tgl_recovery_hpp
#define kern_tgl_recovery_hpp
#include <stdint.h>

namespace TGLRecovery {
template<typename T> inline T &field(void *p, unsigned offset) {
	return *reinterpret_cast<T *>(static_cast<uint8_t *>(p)+offset);
}

// Restart-loop witness (2026-12-07 panic: "submitToRing: Work queue failure
// detected"@IGHardwareRingBuffer.cpp:1762). Three successful resets within ten
// seconds, and not yet quiet for two seconds, means the native event machine is
// cycling the channel: the ring's queued work has already been destroyed by
// those resets, so a further submission from any client trips the ring buffer's
// own work-queue check and panics the machine. Lives in this header so the
// extracted-wrapper test compiles the recording path unchanged.
struct ResetLoop {
	static constexpr unsigned Stamps=8;
	static constexpr uint64_t WindowNs=10000000000ULL,QuietNs=2000000000ULL;
	uint64_t stamps[Stamps] {};
	uint32_t next {};
};
inline ResetLoop &resetLoop() { static ResetLoop state {}; return state; }
inline void noteReset(uint64_t ns) {
	auto &l=resetLoop();
	l.stamps[__atomic_fetch_add(&l.next,1,__ATOMIC_RELAXED)%ResetLoop::Stamps]=ns;
}
inline bool resetLoopActive(uint64_t now) {
	auto &l=resetLoop();
	unsigned recent=0;uint64_t newest=0;
	for (unsigned i=0;i<ResetLoop::Stamps;++i) {
		const auto v=__atomic_load_n(&l.stamps[i],__ATOMIC_ACQUIRE);
		if (!v || v>now) continue;
		if (now-v<=ResetLoop::WindowNs) ++recent;
		if (v>newest) newest=v;
	}
	return recent>=3 && newest && now-newest<=ResetLoop::QuietNs;
}

using SubmitStamp=void (*)(void *);
using WaitStamp=bool (*)(void *,uint32_t *,uint32_t,uint32_t);
struct StampOps { SubmitStamp submit; WaitStamp wait; };
enum class StampStatus : uint8_t { NotRun, Complete, TimedOut };

struct Result {
	uintptr_t ring, context, affected;
	uint32_t index, failuresBefore, failuresAfter;
	bool resetOK;
	uint8_t engine;
	StampStatus stamp;
	uint32_t targetStamp, observedStamp;
};

// Keep the ICL single-pass contract for a failed reset. On every successful
// TGL engine reset with an affected channel, replay the donor's bounded
// completion sequence: resume, increment the affected event stamp, submit and
// wait once. The donor's native function does this for RCS as well as BCS; the
// engine byte only selects its reset path. A timeout accounts a failure and
// returns; never retry under IOAccel's recovery locks.
inline Result resetAndResume(void *channel,const StampOps &stamp) {
	void *ring=field<void *>(channel,0x130);
	void *context=field<void *>(ring,0x20);
	void *affected=field<void *>(context,0xB8); // ICL uses B0, NOT compatible.
	Result result {reinterpret_cast<uintptr_t>(ring),reinterpret_cast<uintptr_t>(context),
		reinterpret_cast<uintptr_t>(affected),affected ? field<uint32_t>(affected,0x20) : 0,
		affected ? field<uint32_t>(affected,0x17C) : 0,0,false,0,StampStatus::NotRun,0,0};
	using Reset=bool (*)(void *,void *);
	result.resetOK=field<Reset>(field<void *>(ring,0),0x168)(ring,context);
	result.engine=field<uint8_t>(ring,0x40); // Donor's Blit ring type is 2.
	if (affected) {
		if (!result.resetOK) ++field<uint32_t>(affected,0x17C);
		result.failuresAfter=field<uint32_t>(affected,0x17C);
	}
	// Reload after reset, as the native ICL caller does.
	void *owner=field<void *>(channel,0x18);
	void *scheduler=field<void *>(owner,0x1250); // ICL uses1280.
	using Resume=void (*)(void *);
	field<Resume>(field<void *>(scheduler,0),0x180)(scheduler);
	if (result.resetOK && affected) {
		// Native resume can change owner state; reload exactly as the TGL caller.
		owner=field<void *>(channel,0x18);
		void *events=field<void *>(owner,0x380);
		using IncrementStamp=void (*)(void *,int);
		field<IncrementStamp>(field<void *>(events,0),0x1D8)(events,field<int>(affected,0x20));
		stamp.submit(affected);
		result.targetStamp=field<uint32_t>(affected,0x178);
		// Donor sleepForStamp returns true for timeout, false if stamp reached.
		const bool timedOut=stamp.wait(ring,&result.observedStamp,result.targetStamp,1000000);
		result.stamp=timedOut ? StampStatus::TimedOut : StampStatus::Complete;
		if (timedOut) ++field<uint32_t>(affected,0x17C);
		result.failuresAfter=field<uint32_t>(affected,0x17C);
	}
	return result;
}
}
#endif
