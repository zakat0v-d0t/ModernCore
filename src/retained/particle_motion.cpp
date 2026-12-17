#include "particle_motion.h"
#include "motion_tracker.h"
#include "ped_attach_lock.h"

#include <math.h>
#include <string.h>

namespace mc::retained {

namespace {
inline void QuatMulConjBPm(const float a[4], const float b[4], float out[4])
{
	const float bx = -b[0], by = -b[1], bz = -b[2], bw = b[3];
	out[0] = a[3] * bx + a[0] * bw + a[1] * bz - a[2] * by;
	out[1] = a[3] * by - a[0] * bz + a[1] * bw + a[2] * bx;
	out[2] = a[3] * bz + a[0] * by - a[1] * bx + a[2] * bw;
	out[3] = a[3] * bw - a[0] * bx - a[1] * by - a[2] * bz;
	if (out[3] < 0.0f) { out[0] = -out[0]; out[1] = -out[1]; out[2] = -out[2]; out[3] = -out[3]; }
	const float n = sqrtf(out[0] * out[0] + out[1] * out[1] + out[2] * out[2] + out[3] * out[3]);
	if (n > 1e-6f) { const float inv = 1.0f / n; out[0] *= inv; out[1] *= inv; out[2] *= inv; out[3] *= inv; }
	else { out[0] = out[1] = out[2] = 0.0f; out[3] = 1.0f; }
}
inline void QuatMulPm(const float a[4], const float b[4], float out[4])
{
	out[0] = a[3] * b[0] + a[0] * b[3] + a[1] * b[2] - a[2] * b[1];
	out[1] = a[3] * b[1] - a[0] * b[2] + a[1] * b[3] + a[2] * b[0];
	out[2] = a[3] * b[2] + a[0] * b[1] - a[1] * b[0] + a[2] * b[3];
	out[3] = a[3] * b[3] - a[0] * b[0] - a[1] * b[1] - a[2] * b[2];
	if (out[3] < 0.0f) { out[0] = -out[0]; out[1] = -out[1]; out[2] = -out[2]; out[3] = -out[3]; }
	const float n = sqrtf(out[0] * out[0] + out[1] * out[1] + out[2] * out[2] + out[3] * out[3]);
	if (n > 1e-6f) { const float inv = 1.0f / n; out[0] *= inv; out[1] *= inv; out[2] *= inv; out[3] *= inv; }
	else { out[0] = out[1] = out[2] = 0.0f; out[3] = 1.0f; }
}
inline void QuatRotVecPm(const float q[4], const float v[3], float out[3])
{
	const float tx = 2.0f * (q[1] * v[2] - q[2] * v[1]);
	const float ty = 2.0f * (q[2] * v[0] - q[0] * v[2]);
	const float tz = 2.0f * (q[0] * v[1] - q[1] * v[0]);
	out[0] = v[0] + q[3] * tx + (q[1] * tz - q[2] * ty);
	out[1] = v[1] + q[3] * ty + (q[2] * tx - q[0] * tz);
	out[2] = v[2] + q[3] * tz + (q[0] * ty - q[1] * tx);
}
inline void QuatMulConjAPm(const float a[4], const float b[4], float out[4])
{
	const float ca[4] = { -a[0], -a[1], -a[2], a[3] };
	QuatMulPm(ca, b, out);
}
} // namespace

// -----------------------------------------------------------------------------
// MotionTracker VehicleAttachLock & proximity helpers (kept here to stay <= 1000 LOC)
// -----------------------------------------------------------------------------

void MotionTracker::RecordVehSnap(rw::RwFrame *root, uint32_t mid, const float pos[3], const float quat[4],
                                  bool hasPrev, const float prevPos[3], const float prevQuat[4], bool isLocal)
{
	if (!root || mid == 0u) return;
	for (uint32_t i = 0u; i < m_vehSnapCnt; ++i) {
		if (m_vehSnaps[i].root == root) { m_vehSnaps[i].mid = mid; return; }
	}
	if (m_vehSnapCnt >= kMaxVehSnaps) return;
	VehSnap &vs = m_vehSnaps[m_vehSnapCnt++];
	vs.root = root; vs.mid = mid; vs.hasPrev = hasPrev; vs.isLocal = isLocal;
	memcpy(vs.pos, pos, 12u); memcpy(vs.quat, quat, 16u);
	if (hasPrev) { memcpy(vs.prevPos, prevPos, 12u); memcpy(vs.prevQuat, prevQuat, 16u); }
}

uint32_t MotionTracker::ResolveVehicleAttach(Entry &e, uint64_t frameId, const float currPos[3], const float currQuat[4],
                                             bool hasPrevObj, const float prevObjPos[3], const float prevObjQuat[4],
                                             bool &outIsLocalVeh)
{
	outIsLocalVeh = false;
	if (m_inResolveVehAttach) return 0u;
	struct Guard { bool &f; explicit Guard(bool &b) : f(b) { f = true; } ~Guard() { f = false; } } guard(m_inResolveVehAttach);

	auto findVehSnap = [&](uintptr_t rootKey) -> const VehSnap * {
		for (uint32_t i = 0u; i < m_vehSnapCnt; ++i)
			if (reinterpret_cast<uintptr_t>(m_vehSnaps[i].root) == rootKey) return &m_vehSnaps[i];
		return nullptr;
	};
	auto latchVehLock = [&](const VehSnap &v) -> uint32_t {
		const float invQ[4] = { -v.quat[0], -v.quat[1], -v.quat[2], v.quat[3] };
		const float relC[3] = { currPos[0] - v.pos[0], currPos[1] - v.pos[1], currPos[2] - v.pos[2] };
		QuatRotVecPm(invQ, relC, e.vehLocalPos);
		QuatMulConjAPm(v.quat, currQuat, e.vehLocalQuat);
		e.attachedVehRoot = reinterpret_cast<uintptr_t>(v.root);
		e.vehMissCount    = 0u;
		outIsLocalVeh     = v.isLocal;
		return v.mid;
	};

	// 0. Deterministic native CPhysical::m_pAttachedTo -> CVehicle RwFrame::root lock from CObject::Render.
	ActiveObjectAttachHint attachHint{};
	if (PedAttachLock::GetActiveObjectAttachHint(attachHint) && attachHint.parentType == 2u && attachHint.parentRoot != nullptr) {
		const uintptr_t hintRootKey = reinterpret_cast<uintptr_t>(attachHint.parentRoot);
		const VehSnap *locked = findVehSnap(hintRootKey);
		if (!locked) {
			if (Entry *ve = FindOrAlloc(hintRootKey)) ve->vehicleRootFrame = frameId;
			float pad = 0.0f;
			TrackFrame(attachHint.parentRoot, frameId, pad, 0, nullptr, true);
			locked = findVehSnap(hintRootKey);
		}
		if (locked && locked->mid != 0u)
			return latchVehLock(*locked);
		e.attachedVehRoot = 0u;
		e.vehMissCount    = 0u;
		return 0u;
	}

	// 1. Persistent RwFrame lock verification (works across cull-reentry & SIM_SPIKE frames where !hasPrevObj).
	if (e.attachedVehRoot != 0u) {
		const VehSnap *locked = findVehSnap(e.attachedVehRoot);
		if (!locked) {
			for (uint32_t i = 0u; i < m_prevVehSnapCnt; ++i) {
				if (reinterpret_cast<uintptr_t>(m_prevVehSnaps[i].root) == e.attachedVehRoot && m_prevVehSnaps[i].root) {
					float pad = 0.0f;
					if (Entry *ve = FindOrAlloc(e.attachedVehRoot)) ve->vehicleRootFrame = frameId;
					TrackFrame(m_prevVehSnaps[i].root, frameId, pad, 0, nullptr, true);
					locked = findVehSnap(e.attachedVehRoot);
					break;
				}
			}
		}
		if (locked && locked->mid != 0u) {
			const float pdx = currPos[0] - locked->pos[0], pdy = currPos[1] - locked->pos[1], pdz = currPos[2] - locked->pos[2];
			const float pd2 = pdx * pdx + pdy * pdy + pdz * pdz;
			float vehStep2 = 0.0f;
			if (locked->hasPrev) {
				const float vdx = locked->pos[0] - locked->prevPos[0], vdy = locked->pos[1] - locked->prevPos[1], vdz = locked->pos[2] - locked->prevPos[2];
				vehStep2 = vdx * vdx + vdy * vdy + vdz * vdz;
			}
			float rotOff[3]{}, predQ[4]{};
			QuatRotVecPm(locked->quat, e.vehLocalPos, rotOff);
			QuatMulPm(locked->quat, e.vehLocalQuat, predQ);
			const float ex = currPos[0] - (locked->pos[0] + rotOff[0]);
			const float ey = currPos[1] - (locked->pos[1] + rotOff[1]);
			const float ez = currPos[2] - (locked->pos[2] + rotOff[2]);
			const float err2 = ex * ex + ey * ey + ez * ez;
			const float qd = fabsf(currQuat[0] * predQ[0] + currQuat[1] * predQ[1] + currQuat[2] * predQ[2] + currQuat[3] * predQ[3]);
			const float keepErr2 = (vehStep2 * 0.25f > 0.25f) ? (vehStep2 * 0.25f) : 0.25f;
			const float keepQd   = (vehStep2 > 4.0f) ? 0.90f : 0.95f;
			if (err2 < keepErr2 && qd > keepQd) {
				e.vehMissCount = 0u;
				outIsLocalVeh  = locked->isLocal;
				return locked->mid;
			}
			if (pd2 <= 144.0f && ++e.vehMissCount < 3u) {
				outIsLocalVeh = locked->isLocal;
				return locked->mid;
			}
			e.attachedVehRoot = 0u;
			e.vehMissCount    = 0u;
		} else if (++e.vehMissCount >= 3u) {
			e.attachedVehRoot = 0u;
			e.vehMissCount    = 0u;
		}
	}

	if (!hasPrevObj) return 0u;

	auto testVeh = [&](const VehSnap &v) -> bool {
		if (v.mid == 0u || !v.hasPrev) return false;
		const float dx = currPos[0] - v.pos[0], dy = currPos[1] - v.pos[1], dz = currPos[2] - v.pos[2];
		if (dx * dx + dy * dy + dz * dz > 64.0f) return false; // <= 8.0 m from vehicle pivot
		const float vdx = v.pos[0] - v.prevPos[0], vdy = v.pos[1] - v.prevPos[1], vdz = v.pos[2] - v.prevPos[2];
		const float vSpd2 = vdx * vdx + vdy * vdy + vdz * vdz;
		const float vdot = fabsf(v.quat[0] * v.prevQuat[0] + v.quat[1] * v.prevQuat[1] + v.quat[2] * v.prevQuat[2] + v.quat[3] * v.prevQuat[3]);
		if (vSpd2 < 1e-6f && vdot > 0.999995f && !v.isLocal) return false;
		float dq[4]{}, rel[3] = { prevObjPos[0] - v.prevPos[0], prevObjPos[1] - v.prevPos[1], prevObjPos[2] - v.prevPos[2] }, rRel[3]{}, predQ[4]{};
		QuatMulConjBPm(v.quat, v.prevQuat, dq);
		QuatRotVecPm(dq, rel, rRel);
		QuatMulPm(dq, prevObjQuat, predQ);
		const float ex = currPos[0] - (v.pos[0] + rRel[0]), ey = currPos[1] - (v.pos[1] + rRel[1]), ez = currPos[2] - (v.pos[2] + rRel[2]);
		const float qd = fabsf(currQuat[0] * predQ[0] + currQuat[1] * predQ[1] + currQuat[2] * predQ[2] + currQuat[3] * predQ[3]);
		float posTol2 = vSpd2 * 0.08f;
		if (posTol2 < 0.0625f) posTol2 = 0.0625f;
		else if (posTol2 > 4.0f) posTol2 = 4.0f;
		const float qdTol = (vSpd2 > 4.0f) ? 0.96f : 0.985f;
		return (ex * ex + ey * ey + ez * ez < posTol2) && (qd > qdTol);
	};
	for (uint32_t i = 0u; i < m_vehSnapCnt; ++i)
		if (m_vehSnaps[i].isLocal && testVeh(m_vehSnaps[i])) return latchVehLock(m_vehSnaps[i]);
	for (uint32_t i = 0u; i < m_vehSnapCnt; ++i)
		if (!m_vehSnaps[i].isLocal && testVeh(m_vehSnaps[i])) return latchVehLock(m_vehSnaps[i]);
	// Front-to-back render order: an attached plate/neon CObject on a car can render BEFORE that car's CVehicle::Render.
	// Track the nearby car on-demand from m_prevVehSnaps so its current-frame mid is ready immediately!
	for (uint32_t i = 0u; i < m_prevVehSnapCnt; ++i) {
		const auto &pv = m_prevVehSnaps[i];
		if (!pv.root) continue;
		const float dx = currPos[0] - pv.pos[0], dy = currPos[1] - pv.pos[1], dz = currPos[2] - pv.pos[2];
		if (dx * dx + dy * dy + dz * dz > 144.0f) continue; // <= 12.0 m pre-track radius for 80-140 m/s
		bool already = false;
		for (uint32_t j = 0u; j < m_vehSnapCnt; ++j) if (m_vehSnaps[j].root == pv.root) { already = true; break; }
		if (already) continue;
		const uint32_t before = m_vehSnapCnt;
		float pad = 0.0f;
		if (Entry *ve = FindOrAlloc(reinterpret_cast<uintptr_t>(pv.root))) ve->vehicleRootFrame = frameId;
		TrackFrame(pv.root, frameId, pad, 0, nullptr, true);
		for (uint32_t j = before; j < m_vehSnapCnt; ++j)
			if (testVeh(m_vehSnaps[j])) return latchVehLock(m_vehSnaps[j]);
	}
	// Velocity-aligned fallback for SA-MP AttachObjectToVehicle (e.g. neon bars/spoilers) during 1-tick phase lag at high speed.
	const float odx = currPos[0] - prevObjPos[0], ody = currPos[1] - prevObjPos[1], odz = currPos[2] - prevObjPos[2];
	if (odx * odx + ody * ody + odz * odz > 4e-4f) {
		if (const uint32_t vehMid = FindNearestVehicleMotionIdByVelocity(currPos[0], currPos[1], currPos[2], odx, ody, odz, 64.0f)) {
			for (uint32_t i = 0u; i < m_vehSnapCnt; ++i)
				if (m_vehSnaps[i].mid == vehMid) return latchVehLock(m_vehSnaps[i]);
			return vehMid;
		}
	}
	return 0u;
}

bool MotionTracker::IsFrameTrackedOrNearLocal(const rw::RwFrame *fr, const float pos[3]) const
{
	if (!fr || !pos) return false;
	if (m_hasLocalPedPos) {
		const float dx = pos[0] - m_localPedPos[0], dy = pos[1] - m_localPedPos[1], dz = pos[2] - m_localPedPos[2];
		if (dx * dx + dy * dy + dz * dz <= 6.25f) return true; // <= 2.5 m of local ped (accessories, weapons)
	}
	if (m_hasLocalVehPos) {
		const float dx = pos[0] - m_localVehPos[0], dy = pos[1] - m_localVehPos[1], dz = pos[2] - m_localVehPos[2];
		if (dx * dx + dy * dy + dz * dz <= 64.0f) return true; // <= 8.0 m of local vehicle (plate frames, spoilers)
	}
	const uintptr_t key = reinterpret_cast<uintptr_t>(fr);
	uint32_t h = static_cast<uint32_t>(key >> 4u);
	h ^= h >> 16u; h *= 0x85EBCA6Bu; h ^= h >> 13u;
	const size_t idx = static_cast<size_t>(h) & kTableMask;
	for (size_t probe = 0; probe < 16u; ++probe) {
		const uintptr_t k = m_keys[(idx + probe) & kTableMask];
		if (k == key) return true;
		if (k == 0u) break;
	}
	return false;
}

uint32_t MotionTracker::FindNearestVehicleMotionId(float wx, float wy, float wz, float maxDistSq) const
{
	uint32_t bestId = 0u;
	float bestD2 = maxDistSq;
	for (uint32_t i = 0u; i < m_vehSnapCnt; ++i) {
		const auto &v = m_vehSnaps[i];
		if (v.mid == 0u || v.mid >= m_deltas.size()) continue;
		const float dx = wx - v.pos[0], dy = wy - v.pos[1], dz = wz - v.pos[2];
		const float d2 = dx * dx + dy * dy + dz * dz;
		const float lim = v.isLocal ? (maxDistSq > 64.0f ? maxDistSq : 64.0f) : bestD2;
		if (d2 > lim) continue;
		const auto &gd = m_deltas[v.mid];
		const float spd2 = gd.negDeltaPos[0] * gd.negDeltaPos[0] + gd.negDeltaPos[1] * gd.negDeltaPos[1] + gd.negDeltaPos[2] * gd.negDeltaPos[2];
		if (!v.isLocal && spd2 < 4e-4f) continue; // ignore parked remote cars
		if (v.isLocal) return v.mid;
		bestD2 = d2; bestId = v.mid;
	}
	return bestId;
}

uint32_t MotionTracker::FindNearestVehicleMotionIdByVelocity(float wx, float wy, float wz,
                                                             float dx, float dy, float dz, float maxDistSq) const
{
	uint32_t bestId = 0u;
	float bestD2 = maxDistSq;
	for (uint32_t i = 0u; i < m_vehSnapCnt; ++i) {
		const auto &v = m_vehSnaps[i];
		if (v.mid == 0u || v.mid >= m_deltas.size()) continue;
		const float rx = wx - v.pos[0], ry = wy - v.pos[1], rz = wz - v.pos[2];
		const float d2 = rx * rx + ry * ry + rz * rz;
		const float lim = v.isLocal ? (maxDistSq > 64.0f ? maxDistSq : 64.0f) : bestD2;
		if (d2 > lim) continue;
		const auto &gd = m_deltas[v.mid];
		const float r[3] = { rx, ry, rz };
		float rPrev[3]{};
		QuatRotVecPm(gd.backQuat, r, rPrev);
		const float vx = -gd.negDeltaPos[0] + (r[0] - rPrev[0]);
		const float vy = -gd.negDeltaPos[1] + (r[1] - rPrev[1]);
		const float vz = -gd.negDeltaPos[2] + (r[2] - rPrev[2]);
		const float vSpd2 = vx * vx + vy * vy + vz * vz;
		if (vSpd2 < 1e-4f) continue;
		if (dx * vx + dy * vy + dz * vz <= 0.0f) continue;
		const float ex = dx - vx, ey = dy - vy, ez = dz - vz;
		const float err2 = ex * ex + ey * ey + ez * ez;
		const float maxErr2 = (vSpd2 * 0.35f > 0.49f) ? (vSpd2 * 0.35f) : 0.49f;
		if (err2 >= maxErr2) continue;
		if (v.isLocal) return v.mid;
		bestD2 = d2; bestId = v.mid;
	}
	return bestId;
}

ParticleMotionTracker &ParticleMotionTracker::Instance()
{
	static ParticleMotionTracker s_inst;
	return s_inst;
}

uint32_t ParticleMotionTracker::HashCell(int32_t gx, int32_t gy, int32_t gz)
{
	const uint32_t h = static_cast<uint32_t>(gx) * 73856093u ^
	                   static_cast<uint32_t>(gy) * 19349663u ^
	                   static_cast<uint32_t>(gz) * 83492791u;
	return h & kGridMask;
}

void ParticleMotionTracker::ResetAll()
{
	m_cnt[0]     = 0u;
	m_cnt[1]     = 0u;
	m_curIdx     = 0u;
	m_curFrameId = UINT64_MAX;
}

void ParticleMotionTracker::BeginFrameIfNeeded(uint64_t frameId)
{
	if (m_curFrameId == frameId)
		return;

	const bool consecutive = (m_curFrameId != UINT64_MAX) && (frameId == m_curFrameId + 1u);
	m_curFrameId = frameId;

	if (!consecutive) {
		m_cnt[0] = 0u;
		m_cnt[1] = 0u;
		m_curIdx = 0u;
		memset(m_gridHead, 0xFF, sizeof(m_gridHead));
		return;
	}

	const uint32_t prevIdx = m_curIdx;
	m_curIdx               = m_curIdx ^ 1u;
	m_cnt[m_curIdx]        = 0u;
	memset(m_gridHead, 0xFF, sizeof(m_gridHead));

	const uint32_t prevCnt = m_cnt[prevIdx];
	auto *prevArr          = m_buf[prevIdx];
	for (uint32_t i = 0u; i < prevCnt; ++i) {
		ParticleRec &p = prevArr[i];
		p.used       = false;
		p.predPos[0] = p.pos[0] + p.vel[0];
		p.predPos[1] = p.pos[1] + p.vel[1];
		p.predPos[2] = p.pos[2] + p.vel[2];
		const int32_t gx = static_cast<int32_t>(floorf(p.predPos[0] * 0.5f));
		const int32_t gy = static_cast<int32_t>(floorf(p.predPos[1] * 0.5f));
		const int32_t gz = static_cast<int32_t>(floorf(p.predPos[2] * 0.5f));
		const uint32_t b = HashCell(gx, gy, gz);
		p.nextInCell     = m_gridHead[b];
		m_gridHead[b]    = static_cast<int32_t>(i);
	}
}

uint32_t ParticleMotionTracker::TrackQuad(uint64_t frameId, float cx, float cy, float cz, float sizeSq)
{
	if (!isfinite(cx) || !isfinite(cy) || !isfinite(cz) || !(sizeSq > 1e-6f))
		return 0u;

	BeginFrameIfNeeded(frameId);

	const uint32_t prevIdx = m_curIdx ^ 1u;
	const uint32_t prevCnt = m_cnt[prevIdx];
	auto *prevArr          = m_buf[prevIdx];

	int32_t bestIdx = -1;
	float   bestD2  = 0.36f; // 0.6 m max prediction error prevents cross-quad teleportation in dense plumes
	bool    wasStatic = false;

	if (prevCnt > 0u) {
		const int32_t gx0 = static_cast<int32_t>(floorf(cx * 0.5f));
		const int32_t gy0 = static_cast<int32_t>(floorf(cy * 0.5f));
		const int32_t gz0 = static_cast<int32_t>(floorf(cz * 0.5f));
		for (int32_t dz = -1; dz <= 1; ++dz) {
			for (int32_t dy = -1; dy <= 1; ++dy) {
				for (int32_t dx = -1; dx <= 1; ++dx) {
					int32_t idx = m_gridHead[HashCell(gx0 + dx, gy0 + dy, gz0 + dz)];
					while (idx >= 0) {
						const ParticleRec &p = prevArr[idx];
						if (!p.used && sizeSq >= p.sizeSq * 0.5f && sizeSq <= p.sizeSq * 2.0f) {
							const float sx = cx - p.pos[0], sy = cy - p.pos[1], sz = cz - p.pos[2];
							if (sx * sx + sy * sy + sz * sz <= 1e-4f) wasStatic = true;
							const float px = cx - p.predPos[0], py = cy - p.predPos[1], pz = cz - p.predPos[2];
							const float d2 = px * px + py * py + pz * pz;
							if (d2 < bestD2) { bestD2 = d2; bestIdx = idx; }
						}
						idx = p.nextInCell;
					}
				}
			}
		}
	}

	uint32_t mid = 0u;
	float vx = 0.0f, vy = 0.0f, vz = 0.0f;
	// Vehicle-emitted FX (nitro flames, exhaust glow, 2.5-3.5m side-skirt neon bars): lock moving quads near a moving car
	// (tight quads <= 2.25m^2 weld to nearest car; larger neon bars up to 16m^2 require velocity alignment with vehicle root).
	if (!wasStatic && bestIdx >= 0 && sizeSq <= 16.0f) {
		const ParticleRec &mp = prevArr[bestIdx];
		const float mdx = cx - mp.pos[0], mdy = cy - mp.pos[1], mdz = cz - mp.pos[2];
		if (mdx * mdx + mdy * mdy + mdz * mdz > 1e-3f) {
			const uint32_t vehMid = (sizeSq <= 2.25f)
				? MotionTracker::Instance().FindNearestVehicleMotionId(cx, cy, cz, 16.0f)
				: MotionTracker::Instance().FindNearestVehicleMotionIdByVelocity(cx, cy, cz, mdx, mdy, mdz, 20.25f);
			if (vehMid != 0u) {
				prevArr[bestIdx].used = true;
				vx = mdx; vy = mdy; vz = mdz;
				mid = vehMid;
			}
		}
	}
	if (mid == 0u && bestIdx >= 0) {
		ParticleRec &p = prevArr[bestIdx];
		p.used         = true;
		const float dx = cx - p.pos[0], dy = cy - p.pos[1], dz = cz - p.pos[2];
		const float d2 = dx * dx + dy * dy + dz * dz;
		if (d2 > 1e-5f && d2 <= 2.25f) {
			vx = dx; vy = dy; vz = dz;
			const float currPos[3]  = { cx, cy, cz };
			const float negDelta[3] = { -dx, -dy, -dz };
			mid = MotionTracker::Instance().AddTranslationMotion(frameId, currPos, negDelta);
		}
	} else if (mid == 0u && !wasStatic) {
		// Newly spawned tight exhaust/nitro flame quads (<= 1.0m diag) near a moving vehicle (> ~23 km/h):
		// lock directly to vehicle root and seed velocity from -negDelta so frame t+1 hits bestIdx >= 0.
		if (sizeSq <= 1.0f) {
			if (const uint32_t vehMid = MotionTracker::Instance().FindNearestVehicleMotionId(cx, cy, cz, 20.25f)) {
				float nd[3]{};
				if (MotionTracker::Instance().GetDeltaNegPos(vehMid, nd) &&
				    (nd[0] * nd[0] + nd[1] * nd[1] + nd[2] * nd[2]) > 4e-3f) {
					mid = vehMid;
					vx = -nd[0]; vy = -nd[1]; vz = -nd[2];
				}
			}
		}
		if (mid == 0u && MotionTracker::Instance().HasMovingEntities())
			mid = MotionTracker::Instance().FindNearestVehicleMotionId(cx, cy, cz, 6.25f);
	}

	if (m_cnt[m_curIdx] < kMaxParticles) {
		ParticleRec &dst = m_buf[m_curIdx][m_cnt[m_curIdx]++];
		dst.pos[0]       = cx;
		dst.pos[1]       = cy;
		dst.pos[2]       = cz;
		dst.vel[0]       = vx;
		dst.vel[1]       = vy;
		dst.vel[2]       = vz;
		dst.sizeSq       = sizeSq;
		dst.nextInCell   = -1;
		dst.used         = false;
	}
	return mid;
}

} // namespace mc::retained
