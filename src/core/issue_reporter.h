#pragma once

#include <d3d11.h>
#include <stdint.h>

namespace mc {

struct HitchFrameSample {
	uint64_t frameId  = 0;
	float    dtMs     = 0.0f;
	float    execMs   = 0.0f;
	float    presMs   = 0.0f;
	float    simMs    = 0.0f;
	uint32_t cmdBytes = 0;
	uint32_t dRb      = 0;
	uint32_t dFull    = 0;
	uint32_t dNoow    = 0;
	uint32_t dFnt     = 0;
};

// Records DXGI adapter info once at D3D11Presenter::Init for /debug reports.
void IssueReportRecordGpuInfo(ID3D11Device *dev);

// Records per-frame timing into a lock-free ring and triggers a silent auto-hitch report on real spikes.
void IssueReportRecordFrameTiming(const HitchFrameSample &sample, bool focused);

// Suppresses false hitch triggers right after a D3D9/DXGI device reset.
void IssueReportNotifyDeviceReset();

// Starts a local report (arms 1-frame dump and logs locally to ModernCore.log; no network upload).
void IssueReportSubmitAsync(const char *descriptionAnsi);

// Finalizes a completed debug session file (customDumpPath) locally; no network upload.
void IssueReportSubmitWithDumpAsync(const char *descriptionAnsi, const char *customDumpPath, bool silent = false);

// Called on main/Sim thread (UiTick) to flush completed report status message to SA-MP chat safely.
void IssueReportPollChatStatus();

// Retained for ABI/signature compatibility (local-only build; no-op).
void IssueReportNotifyCrashImmediate(const char *summary);

// Retained for ABI/signature compatibility (local-only build; no-op).
void IssueReportUploadPendingCrashAsync();

// Retained for ABI/signature compatibility (local-only build; no-op).
void IssueReportNotifyBootOrDegradeAsync(const char *tag, const char *reason);

} // namespace mc
