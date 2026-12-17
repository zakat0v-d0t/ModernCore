#include "issue_reporter.h"
#include "config.h"
#include "debug_diag.h"
#include "log.h"
#include "samp_detect.h"

#include <windows.h>
#include <dxgi.h>

#include <stdint.h>
#include <stdio.h>
#include <string.h>

namespace mc {

namespace {

constexpr ULONGLONG kMinIntervalMs    = 12000u;
constexpr size_t    kHitchRingSize    = 32u;
constexpr ULONGLONG kHitchWarmupMs    = 15000ull;
constexpr ULONGLONG kHitchResetCoolMs = 3000ull;
constexpr ULONGLONG kHitchCooldownMs  = 60000ull;
constexpr uint32_t  kMaxAutoHitches   = 5u;

struct GpuMeta {
	char     name[128] = "Unknown";
	uint32_t vendorId  = 0;
	uint32_t deviceId  = 0;
	uint32_t vramMB    = 0;
};

SRWLOCK   g_metaLock = SRWLOCK_INIT;
GpuMeta   g_gpuMeta{};

ULONGLONG g_lastSubmitTick = 0;

SRWLOCK   g_chatLock = SRWLOCK_INIT;
char      g_pendingChat[256] = {};

HitchFrameSample g_hitchRing[kHitchRingSize]{};
size_t           g_hitchHead      = 0;
size_t           g_hitchCount     = 0;
float            g_hitchEmaDtMs   = 0.0f;
ULONGLONG        g_hitchInitMs    = 0;
ULONGLONG        g_hitchResetMs   = 0;
ULONGLONG        g_hitchLastMs    = 0;
uint32_t         g_hitchSentCount = 0;

void SetPendingChat(const char *msg)
{
	AcquireSRWLockExclusive(&g_chatLock);
	_snprintf_s(g_pendingChat, sizeof(g_pendingChat), _TRUNCATE, "%s", msg ? msg : "");
	ReleaseSRWLockExclusive(&g_chatLock);
}

} // namespace

void IssueReportRecordGpuInfo(ID3D11Device *dev)
{
	if (!dev) return;
	IDXGIDevice *dxgiDev = nullptr;
	if (FAILED(dev->QueryInterface(__uuidof(IDXGIDevice), reinterpret_cast<void **>(&dxgiDev))) || !dxgiDev)
		return;
	IDXGIAdapter *adp = nullptr;
	if (SUCCEEDED(dxgiDev->GetAdapter(&adp)) && adp) {
		DXGI_ADAPTER_DESC desc{};
		if (SUCCEEDED(adp->GetDesc(&desc))) {
			AcquireSRWLockExclusive(&g_metaLock);
			WideCharToMultiByte(CP_UTF8, 0, desc.Description, -1, g_gpuMeta.name, sizeof(g_gpuMeta.name), nullptr, nullptr);
			g_gpuMeta.vendorId = desc.VendorId;
			g_gpuMeta.deviceId = desc.DeviceId;
			g_gpuMeta.vramMB   = static_cast<uint32_t>(desc.DedicatedVideoMemory / (1024ull * 1024ull));
			ReleaseSRWLockExclusive(&g_metaLock);
		}
		adp->Release();
	}
	dxgiDev->Release();
}

void IssueReportNotifyDeviceReset()
{
	g_hitchResetMs = GetTickCount64();
}

void IssueReportRecordFrameTiming(const HitchFrameSample &sample, bool focused)
{
	const ULONGLONG now = GetTickCount64();
	if (g_hitchInitMs == 0)
		g_hitchInitMs = now;

	g_hitchRing[g_hitchHead] = sample;
	g_hitchHead = (g_hitchHead + 1u) % kHitchRingSize;
	if (g_hitchCount < kHitchRingSize) ++g_hitchCount;

	const float prevEma = g_hitchEmaDtMs;
	if (sample.dtMs > 0.1f && sample.dtMs < 100.0f)
		g_hitchEmaDtMs = (g_hitchEmaDtMs <= 0.0f) ? sample.dtMs : (g_hitchEmaDtMs * 0.96f + sample.dtMs * 0.04f);

	if (!g_cfg.telemetry || !focused)
		return;
	if ((now - g_hitchInitMs) < kHitchWarmupMs)
		return;
	if (g_hitchResetMs != 0 && (now - g_hitchResetMs) < kHitchResetCoolMs)
		return;
	if (g_hitchSentCount >= kMaxAutoHitches)
		return;
	if (g_hitchLastMs != 0 && (now - g_hitchLastMs) < kHitchCooldownMs)
		return;

	const bool isHardHitch  = (sample.dtMs >= 45.0f && sample.dtMs < 1500.0f);
	const bool isSpikeHitch = (sample.dtMs >= 30.0f && sample.dtMs < 1500.0f &&
	                           prevEma > 0.5f && sample.dtMs >= prevEma * 4.5f);
	if (!isHardHitch && !isSpikeHitch)
		return;

	g_hitchLastMs = now;
	++g_hitchSentCount;

	// Log the last 16 frames leading up to and including the hitch to ModernCore.log.
	const size_t nDump = (g_hitchCount < 16u) ? g_hitchCount : 16u;
	LogWarn("AUTO_HITCH #%u detected: dt=%.2fms (avg=%.2fms) exec=%.2fms pres=%.2fms sim=%.2fms cmd=%uKB dRB=%u dFull=%u dNoow=%u dFnt=%u",
	        g_hitchSentCount, sample.dtMs, prevEma, sample.execMs, sample.presMs, sample.simMs,
	        sample.cmdBytes / 1024u, sample.dRb, sample.dFull, sample.dNoow, sample.dFnt);
	for (size_t i = 0; i < nDump; ++i) {
		const size_t idx = (g_hitchHead + kHitchRingSize - nDump + i) % kHitchRingSize;
		const HitchFrameSample &s = g_hitchRing[idx];
		LogInfo("  HITCH_TRACE[%+d] f=%llu dt=%.2fms exec=%.2fms pres=%.2fms sim=%.2fms cmd=%uKB dRB=%u dFull=%u dNoow=%u dFnt=%u",
		        static_cast<int>(i) - static_cast<int>(nDump - 1u),
		        static_cast<unsigned long long>(s.frameId),
		        s.dtMs, s.execMs, s.presMs, s.simMs, s.cmdBytes / 1024u,
		        s.dRb, s.dFull, s.dNoow, s.dFnt);
	}
}

void IssueReportSubmitAsync(const char *descriptionAnsi)
{
	const ULONGLONG now = GetTickCount64();
	if (g_lastSubmitTick != 0 && (now - g_lastSubmitTick) < kMinIntervalMs) {
		SendSampChatInfo("{FF6EC7}<ModernCore> {FFFFFF}Please wait a few seconds before saving another report.");
		return;
	}
	g_lastSubmitTick = now;
	RequestFrameDump();
	LogInfo("IssueReporter: local report saved to ModernCore.log (%s)",
	        (descriptionAnsi && descriptionAnsi[0]) ? descriptionAnsi : "(no description)");
	SendSampChatInfo("{FF6EC7}<ModernCore> {FFFFFF}Capturing frame dump; saved locally to ModernCore.log");
}

void IssueReportSubmitWithDumpAsync(const char *descriptionAnsi, const char *customDumpPath, bool silent)
{
	g_lastSubmitTick = GetTickCount64();
	LogInfo("IssueReporter: debug report saved locally to ModernCore.log (%s, dump=%s)",
	        (descriptionAnsi && descriptionAnsi[0]) ? descriptionAnsi : "[DEBUG]",
	        (customDumpPath && customDumpPath[0]) ? customDumpPath : "ModernCore_dump.log");
	if (!silent)
		SetPendingChat("{FF6EC7}<ModernCore> {FFFFFF}Debug report saved locally to ModernCore.log");
}

void IssueReportPollChatStatus()
{
	FlushPendingSampChatOnSimThread();
	char msg[256] = {};
	AcquireSRWLockExclusive(&g_chatLock);
	if (g_pendingChat[0]) {
		memcpy(msg, g_pendingChat, sizeof(msg));
		g_pendingChat[0] = '\0';
	}
	ReleaseSRWLockExclusive(&g_chatLock);
	if (msg[0])
		SendSampChatInfo(msg);
}

void IssueReportNotifyCrashImmediate(const char *summary)
{
	(void)summary;
}

void IssueReportUploadPendingCrashAsync()
{
}

void IssueReportNotifyBootOrDegradeAsync(const char *tag, const char *reason)
{
	(void)tag;
	(void)reason;
}

} // namespace mc
