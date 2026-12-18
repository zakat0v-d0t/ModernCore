#pragma once

#include <stdint.h>

namespace mc {

struct TelemetrySnapshot {
	float    renderFps      = 0.0f;
	float    fps1PctLow     = 0.0f;
	float    fps01PctLow    = 0.0f;
	float    renderMs       = 0.0f;
	float    gpuMs          = 0.0f;
	float    simHz          = 0.0f;
	float    simMs          = 0.0f;
	float    hiZCullPct     = 0.0f;
	uint32_t level          = 1u;
	uint32_t freeVaMB       = 0u;
	uint32_t drawsRigid     = 0u;
	uint32_t drawsSkin      = 0u;
	uint32_t drawsIm3D      = 0u;
	uint32_t drawsPass      = 0u;
	uint32_t drawsWorldText = 0u;
	bool     crowdThrottle  = false;
};

static constexpr uint32_t kFrametimeHistLen = 120u;

struct UiOverlayState {
	bool    hudVisible   = false;
	bool    menuOpen     = false;
	int32_t selectedRow  = 0;
	int32_t hoverRow     = -1;
	int32_t mouseX       = 0;
	int32_t mouseY       = 0;
};

void TelemetrySetRenderMetrics(float fps, float low1, float low01, float renderMs, float gpuMs);
void TelemetrySetSimMetrics(float simHz, float simMs);
void TelemetrySetHiZCullPct(float cullPct);
void TelemetrySetDrawsAndVa(uint32_t rigid, uint32_t skin, uint32_t im3d, uint32_t pass,
                            uint32_t worldText, uint32_t level, uint32_t freeVaMB);
void TelemetryRead(TelemetrySnapshot &out);
float TelemetryGetSimMs();

void TelemetryPushFrameTimeMs(float dtMs);
uint32_t TelemetryReadFrameHistory(float *outMs, uint32_t maxCount);
uint64_t TelemetryGetSessionStartMs();
void TelemetrySetCrowdThrottle(bool active);
bool TelemetryIsCrowdThrottleActive();

inline uint32_t EffectiveHbaoQuality(uint32_t cfgAo)
{
	return TelemetryIsCrowdThrottleActive() ? 0u : cfgAo;
}

void UiSetHudVisible(bool vis);
bool UiIsHudVisible();
void UiSetMenuOpen(bool open);
bool UiIsMenuOpen();
void UiSetMenuSelection(int32_t selectedRow, int32_t hoverRow, int32_t mouseX, int32_t mouseY);
void UiReadState(UiOverlayState &out);
void SetDisplayRefreshHz(uint32_t hz);
uint32_t GetDisplayRefreshHz();

} // namespace mc
