#include "overlay_model.h"
#include "../core/config.h"
#include "../core/log.h"
#include "../core/telemetry.h"

#include <algorithm>
#include <atomic>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace mc::ui {

namespace {

static constexpr SettingDescriptor kSettings[kSettingCount] = {
	// ---- Tab 0: General ----
	{
		SettingId::ActiveProfile, 0u, ControlKind::Segment3,
		"ПРОФИЛЬ", "PROFILE", "预设方案",
		"Пресет настроек", "Preset Profile", "画质与性能预设",
		"Пресет настроек", "Preset Profile", "预设方案",
		"Быстро применяет сбалансированный набор графики, сглаживания и PostFX.",
		"Quickly applies a curated preset for graphics, AA and PostFX.",
		"一键切换画质、抗锯齿与后处理预设组合。",
		"/mc profile <fps|bal|hq>", "/mc profile <fps|bal|hq>", "/mc profile <fps|bal|hq>",
		0, 2, 1, false
	},
	{
		SettingId::MaxFps, 0u, ControlKind::SliderInt,
		"ПРОИЗВОДИТЕЛЬНОСТЬ И ФИЗИКА", "PERFORMANCE & PHYSICS", "性能与物理",
		"Лимит FPS", "FPS Limit", "帧率上限 (FPS)",
		"Лимит FPS", "FPS Limit", "帧率上限",
		"Ограничение кадров рендера; 0 (∞) снимает лимит для минимальной задержки.",
		"Caps render FPS; 0 (∞) removes the limit for lowest latency.",
		"限制渲染帧率；设为 0 (∞) 解除上限以获得最低延迟。",
		"0 или 10-10000  |  /mc fps", "0 or 10-10000  |  /mc fps", "0 或 10-10000  |  /mc fps",
		10, 10000, 10, true
	},
	{
		SettingId::SimHz, 0u, ControlKind::SliderInt,
		nullptr, nullptr, nullptr,
		"Тикрейт мира (Sim Hz)", "World Tickrate (Sim Hz)", "世界刷新率 (Sim Hz)",
		"Тикрейт мира", "World Tickrate", "世界刷新率",
		"Частота логики и физики GTA:SA (100 Гц по умолчанию, 0 = 1:1 с FPS).",
		"GTA:SA world physics tickrate (100 Hz default, 0 locks 1:1 to FPS).",
		"GTA:SA 世界逻辑与物理频率（默认 100 Hz，0 为与 FPS 1:1 同步）。",
		"0 или 20-1000  |  /mc tick", "0 or 20-1000  |  /mc tick", "0 或 20-1000  |  /mc tick",
		20, 1000, 5, true
	},
	{
		SettingId::PedTickHz, 0u, ControlKind::SliderInt,
		nullptr, nullptr, nullptr,
		"Тикрейт педа (PedTick)", "Ped Tickrate (PedTick)", "角色物理率 (PedTick)",
		"Тикрейт педа", "Ped Tickrate", "角色物理率",
		"Отдельная физика персонажа и авто для чёткого +C и управления (0 = выкл).",
		"Separate physics rate for your character and car for crisp +C and driving (0 = off).",
		"独立的本地角色与载具物理频率，保持操作跟手（0 为关闭）。",
		"0 или 20-1000  |  /mc pedtick", "0 or 20-1000  |  /mc pedtick", "0 或 20-1000  |  /mc pedtick",
		20, 1000, 10, true
	},
	{
		SettingId::CameraInterp, 0u, ControlKind::Toggle,
		nullptr, nullptr, nullptr,
		"3D-репроекция (0ms камера)", "True-3D Reprojection", "3D 重投影 (0ms 视角)",
		"3D-репроекция", "True-3D Reprojection", "3D 重投影",
		"Вращает камеру напрямую с RawInput и плавно интерполирует авто и педов на GPU.",
		"Rotates camera directly from RawInput and smoothly interpolates cars and peds on GPU.",
		"通过 RawInput 零延迟旋转视角，并由 GPU 平滑插值车辆与人物。",
		"/mc cam", "/mc cam", "/mc cam",
		0, 1, 1, false
	},
	{
		SettingId::BackgroundFps, 0u, ControlKind::SliderInt,
		"ЭНЕРГОСБЕРЕЖЕНИЕ", "POWER & CROWD", "节能与人群",
		"FPS в фоне (Alt-Tab)", "Background FPS", "后台帧率上限",
		"FPS в фоне", "Background FPS", "后台帧率上限",
		"Снижает FPS при свёрнутом или неактивном окне для экономии GPU и тепла (0 = выкл).",
		"Caps FPS while unfocused or minimized to save GPU power and heat (0 = off).",
		"窗口失焦或最小化时限制帧率以降低功耗和发热（0 为关闭）。",
		"0 или 10-60  |  /mc bgfps", "0 or 10-60  |  /mc bgfps", "0 或 10-60  |  /mc bgfps",
		10, 60, 5, true
	},
	{
		SettingId::AdaptiveCrowd, 0u, ControlKind::Toggle,
		nullptr, nullptr, nullptr,
		"Адаптивная толпа", "Adaptive Crowd", "人群自适应降载",
		"Адаптивная толпа", "Adaptive Crowd", "人群自适应降载",
		"Временно отключает тяжёлое HBAO+ при большом скоплении игроков для ровного FPS.",
		"Temporarily disables heavy HBAO+ in dense player crowds to keep FPS smooth.",
		"在玩家密集区域自动暂停高开销 HBAO+ 以维持流畅帧率。",
		"/mc crowd", "/mc crowd", "/mc crowd",
		0, 1, 1, false
	},
	{
		SettingId::Language, 0u, ControlKind::Segment3,
		"СИСТЕМА", "SYSTEM", "系统",
		"Язык интерфейса", "Interface Language", "界面语言",
		"Язык", "Language", "界面语言",
		"Мгновенно меняет язык меню, сообщений в чате и ModernCore.ini.",
		"Immediately switches menu, chat messages and ModernCore.ini language.",
		"立即切换菜单、聊天提示和 ModernCore.ini 的界面语言。",
		"/mc lang <ru|en|zh>", "/mc lang <ru|en|zh>", "/mc lang <ru|en|zh>",
		0, 2, 1, false
	},
	{
		SettingId::ResetDefaults, 0u, ControlKind::ActionReset,
		nullptr, nullptr, nullptr,
		"Сбросить настройки", "Reset Settings", "重置设置",
		"Сброс настроек", "Reset Settings", "重置默认设置",
		"Возвращает все параметры ModernCore к стандартным значениям.",
		"Restores all ModernCore settings back to default values.",
		"将所有 ModernCore 参数恢复为默认值。",
		"/mc reset", "/mc reset", "/mc reset",
		0, 0, 0, false
	},
	// ---- Tab 1: Graphics ----
	{
		SettingId::ForceAniso, 1u, ControlKind::Segment4,
		"СГЛАЖИВАНИЕ И ФИЛЬТРАЦИЯ", "FILTERING & AA", "过滤与抗锯齿",
		"Анизотропия (AF)", "Anisotropic (AF)", "各向异性过滤",
		"Анизотропная фильтрация", "Anisotropic Filtering", "各向异性过滤",
		"Повышает чёткость дорог и текстур под острым углом почти без потери FPS.",
		"Sharpens roads and textures viewed at oblique angles with near-zero FPS cost.",
		"提升斜视角路面与贴图清晰度，几乎不影响帧率。",
		"/mc af <0|4|8|16>", "/mc af <0|4|8|16>", "/mc af <0|4|8|16>",
		0, 3, 1, false
	},
	{
		SettingId::ForceMsaa, 1u, ControlKind::Segment5,
		nullptr, nullptr, nullptr,
		"Сглаживание (MSAA)", "Anti-Aliasing (MSAA)", "多重采样 (MSAA)",
		"Сглаживание MSAA", "MSAA Anti-Aliasing", "MSAA 抗锯齿",
		"Аппаратное сглаживание краёв геометрии; Авто использует настройку игры.",
		"Hardware edge anti-aliasing; Auto follows the game's own setting.",
		"硬件几何边缘抗锯齿；自动模式沿用游戏内设置。",
		"/mc msaa <auto|off|2|4|8>", "/mc msaa <auto|off|2|4|8>", "/mc msaa <auto|off|2|4|8>",
		0, 4, 1, false
	},
	{
		SettingId::AmbientOcclusion, 1u, ControlKind::Segment3,
		nullptr, nullptr, nullptr,
		"Затенение (HBAO+)", "Ambient Occlusion", "环境光遮蔽 (HBAO+)",
		"Затенение HBAO+", "HBAO+ Occlusion", "HBAO+ 环境光遮蔽",
		"Объёмные контактные тени в углах зданий, под авто и у бордюров.",
		"Volumetric contact shadows in building corners, under cars and along curbs.",
		"在建筑墙角、车底与路缘生成立体接触阴影。",
		"/mc ao <0|1|2>", "/mc ao <0|1|2>", "/mc ao <0|1|2>",
		0, 2, 1, false
	},
	{
		SettingId::CasStrength, 1u, ControlKind::SliderInt,
		"ПОСТОБРАБОТКА (POSTFX)", "POST-PROCESSING", "画面后处理",
		"Резкость (CAS)", "Sharpening (CAS)", "锐化强度 (CAS)",
		"FidelityFX CAS", "FidelityFX CAS", "FidelityFX CAS 锐化",
		"Контрастная адаптивная резкость делает картинку чётче без артефактов.",
		"Contrast-adaptive sharpening boosts clarity without ringing artifacts.",
		"对比度自适应锐化，提升画面清晰度且无明显锯齿噪点。",
		"0-100%  |  /mc cas", "0-100%  |  /mc cas", "0-100%  |  /mc cas",
		0, 100, 5, false
	},
	{
		SettingId::ColorVibrance, 1u, ControlKind::SliderInt,
		nullptr, nullptr, nullptr,
		"Насыщенность", "Color Vibrance", "色彩鲜艳度",
		"Насыщенность цвета", "Color Vibrance", "色彩鲜艳度",
		"Мягко усиливает или приглушает цвета, не пересвечивая кожу и небо.",
		"Gently boosts or softens color saturation without clipping bright tones.",
		"温和增强或降低画面饱和度，避免高光和肤色过曝。",
		"-50..100  |  /mc vib", "-50..100  |  /mc vib", "-50..100  |  /mc vib",
		-50, 100, 5, false
	},
	{
		SettingId::ColorContrast, 1u, ControlKind::SliderInt,
		nullptr, nullptr, nullptr,
		"Контрастность", "Contrast", "对比度",
		"Контрастность", "Contrast", "对比度",
		"Регулирует разницу между светлыми и тёмными участками (100% = стандарт).",
		"Adjusts separation between highlights and shadows (100% = neutral).",
		"调节明暗对比强度（100% 为默认无变化）。",
		"50-150%", "50-150%", "50-150%",
		50, 150, 5, false
	},
	{
		SettingId::ColorGamma, 1u, ControlKind::SliderInt,
		nullptr, nullptr, nullptr,
		"Гамма (яркость)", "Gamma", "伽马亮度",
		"Постобработка гаммы", "PostFX Gamma", "后处理伽马",
		"Осветляет или затемняет средние тона и тени в игре (100% = стандарт).",
		"Brightens or darkens midtones and shadows in real time (100% = neutral).",
		"实时提亮或压暗游戏中间调与暗部（100% 为默认）。",
		"70-150%", "70-150%", "70-150%",
		70, 150, 5, false
	},
	{
		SettingId::ExclusiveFullscreen, 1u, ControlKind::Toggle,
		"ЭКРАН", "DISPLAY", "显示",
		"Exclusive Fullscreen (FSE)", "Exclusive Fullscreen (FSE)", "独占全屏 (FSE)",
		"Exclusive Fullscreen", "Exclusive Fullscreen", "独占全屏模式",
		"Полноэкранный режим DXGI в обход DWM Windows для минимальной задержки.",
		"True DXGI fullscreen bypassing Windows DWM for lowest display latency.",
		"绕过 Windows DWM 的原生 DXGI 独占全屏，降低显示延迟。",
		"/mc fse", "/mc fse", "/mc fse",
		0, 1, 1, false
	},
	// ---- Tab 2: HUD ----
	{
		SettingId::HudEnabled, 2u, ControlKind::Toggle,
		"ИНТЕРФЕЙС И HUD", "TELEMETRY HUD", "性能监控 HUD",
		"HUD телеметрии", "Telemetry HUD", "性能监控 HUD",
		"HUD телеметрии", "Telemetry HUD", "性能监控 HUD",
		"Строка телеметрии с FPS, 1% Low, тикрейтом мира, CPU/GPU и свободной памятью.",
		"Telemetry strip showing FPS, 1% Low, world tickrate, CPU/GPU and free VA memory.",
		"显示 FPS、1% Low、世界频率、CPU/GPU 与可用内存的监控条。",
		"/mc hud", "/mc hud", "/mc hud",
		0, 1, 1, false
	},
	{
		SettingId::HudPosition, 2u, ControlKind::Segment4,
		nullptr, nullptr, nullptr,
		"Позиция HUD", "HUD Position", "HUD 位置",
		"Позиция HUD", "HUD Position", "HUD 位置",
		"Выбирает край экрана для строки телеметрии и графика фреймтайма.",
		"Chooses which screen edge anchors the telemetry strip and frametime graph.",
		"选择监控状态栏与帧时间曲线停靠的屏幕位置。",
		"/mc hudpos <0-3>", "/mc hudpos <0-3>", "/mc hudpos <0-3>",
		0, 3, 1, false
	},
	{
		SettingId::HudCompact, 2u, ControlKind::Toggle,
		nullptr, nullptr, nullptr,
		"Компактный HUD", "Compact HUD", "精简模式 HUD",
		"Компактный HUD", "Compact HUD", "精简模式 HUD",
		"Оставляет только ключевые показатели: FPS, 1% Low и время кадра.",
		"Shows only essential metrics: FPS, 1% Low and frame time.",
		"仅保留核心指标：FPS、1% Low 与帧时间。",
		"", "", "",
		0, 1, 1, false
	},
	{
		SettingId::HudGraph, 2u, ControlKind::Toggle,
		nullptr, nullptr, nullptr,
		"График фреймтайма", "Frametime Graph", "帧时间曲线图",
		"График фреймтайма", "Frametime Graph", "帧时间曲线图",
		"Живая шкала времени последних кадров для отслеживания фризов и статтеров.",
		"Live sparkline of recent frame times to spot hitches and stutters.",
		"实时显示近期帧时间柱状图，便于发现卡顿与掉帧。",
		"", "", "",
		0, 1, 1, false
	},
	{
		SettingId::HudClock, 2u, ControlKind::Toggle,
		nullptr, nullptr, nullptr,
		"Часы и таймер сессии", "Clock & Session", "时钟与时长",
		"Часы и таймер", "Clock & Session Timer", "时钟与会话计时",
		"Показывает локальное время и длительность текущей игровой сессии в HUD.",
		"Displays local time and current session elapsed time on the HUD.",
		"在 HUD 中显示本地时间及本次游戏已运行时间。",
		"", "", "",
		0, 1, 1, false
	},
	{
		SettingId::MenuHotkey, 2u, ControlKind::Keybind,
		"УПРАВЛЕНИЕ", "CONTROLS", "控制",
		"Клавиша меню", "Menu Hotkey", "菜单快捷键",
		"Клавиша открытия меню", "Menu Hotkey", "菜单快捷键",
		"Кликни справа и нажми любую клавишу для переназначения (ESC отменяет).",
		"Click on the right and press any key to rebind (ESC cancels).",
		"点击右侧按钮后按任意键重新绑定（按 ESC 取消）。",
		"", "", "",
		0, 0, 0, false
	},
};

// Piecewise control points for ergonomic slider feel (common targets sit nicely spaced across the track).
struct SliderStop {
	float    t;
	uint32_t v;
};

static constexpr SliderStop kFpsStops[] = {
	{ 0.00f,    0u },
	{ 0.08f,   30u },
	{ 0.24f,  100u },
	{ 0.42f,  165u },
	{ 0.60f,  240u },
	{ 0.78f,  400u },
	{ 1.00f, 1000u },
};

static constexpr SliderStop kSimStops[] = {
	{ 0.00f,   0u },
	{ 0.09f,  20u },
	{ 0.28f,  60u },
	{ 0.50f, 100u },
	{ 0.70f, 165u },
	{ 0.86f, 250u },
	{ 1.00f, 500u },
};

static constexpr SliderStop kPedStops[] = {
	{ 0.00f,    0u },
	{ 0.09f,   20u },
	{ 0.26f,   60u },
	{ 0.46f,  100u },
	{ 0.66f,  240u },
	{ 0.84f,  500u },
	{ 1.00f, 1000u },
};

static constexpr SliderStop kBgFpsStops[] = {
	{ 0.00f,  0u },
	{ 0.14f, 10u },
	{ 0.35f, 20u },
	{ 0.58f, 30u },
	{ 0.80f, 45u },
	{ 1.00f, 60u },
};

float MapValToStops(uint32_t val, const SliderStop *stops, size_t n)
{
	if (val == 0u) return 0.0f;
	if (val <= stops[1].v) return stops[1].t;
	if (val >= stops[n - 1].v) return 1.0f;
	for (size_t i = 1; i + 1 < n; ++i) {
		if (val <= stops[i + 1].v) {
			const float span = static_cast<float>(stops[i + 1].v - stops[i].v);
			const float f    = (span > 0.0f) ? (static_cast<float>(val - stops[i].v) / span) : 0.0f;
			return stops[i].t + f * (stops[i + 1].t - stops[i].t);
		}
	}
	return 1.0f;
}

uint32_t MapStopsToVal(float frac, const SliderStop *stops, size_t n, uint32_t step)
{
	if (frac < stops[1].t * 0.55f) return 0u;
	if (frac <= stops[1].t) return stops[1].v;
	if (frac >= 1.0f) return stops[n - 1].v;
	for (size_t i = 1; i + 1 < n; ++i) {
		if (frac <= stops[i + 1].t) {
			const float tSpan = stops[i + 1].t - stops[i].t;
			const float f     = (tSpan > 0.0f) ? ((frac - stops[i].t) / tSpan) : 0.0f;
			const float raw   = static_cast<float>(stops[i].v) + f * static_cast<float>(stops[i + 1].v - stops[i].v);
			uint32_t v = static_cast<uint32_t>(floorf(raw + 0.5f));
			// Soft-snap to common clean milestones when close (5px feel).
			const uint32_t q = (v >= 200u) ? (step * 2u) : step;
			if (q > 1u) {
				v = ((v + q / 2u) / q) * q;
			}
			if (v < stops[1].v) v = stops[1].v;
			if (v > stops[n - 1].v) v = stops[n - 1].v;
			return v;
		}
	}
	return stops[n - 1].v;
}

SRWLOCK           g_stateLock = SRWLOCK_INIT;
DrawerRenderState g_renderState{};

std::atomic<uint32_t> g_swapW{ 0u };
std::atomic<uint32_t> g_swapH{ 0u };

SRWLOCK  g_lblLock = SRWLOCK_INIT;
float    g_lblWidths[kSettingCount]{};
uint32_t g_lblSw = 0u;
uint32_t g_lblSh = 0u;

float Sc(float px, float scale)
{
	return floorf(px * scale + 0.5f);
}

} // namespace

float ComputeDrawerScale(uint32_t sw, uint32_t sh)
{
	if (sw == 0u || sh == 0u) return 1.0f;
	// Base design fits cleanly in ~740px tall at scale=1.0 (1080p), gracefully scales down on 720p/800x600.
	const float shScale = static_cast<float>(sh) / 920.0f;
	const float swScale = static_cast<float>(sw) / 1380.0f;
	float s = (shScale < swScale) ? shScale : swScale;
	if (s < 0.72f) s = 0.72f;
	if (s > 1.15f) s = 1.15f;
	// Guarantee vertical fit inside viewport with breathing room.
	const float maxFitScale = (static_cast<float>(sh) - 12.0f) / 920.0f;
	if (maxFitScale > 0.58f && s > maxFitScale)
		s = maxFitScale;
	return s;
}

void ComputeDrawerLayout(uint32_t sw, uint32_t sh, DrawerLayout &out, const float *labelWidths, int32_t activeTab)
{
	out = DrawerLayout{};
	if (activeTab < 0 || activeTab >= kTabCount) activeTab = 0;

	const float fsw = static_cast<float>(sw);
	const float fsh = static_cast<float>(sh);
	const float s   = ComputeDrawerScale(sw, sh);
	out.scale = s;
	out.padX  = Sc(26.0f, s);

	float panelW = Sc(520.0f, s);
	const float maxW = floorf(fsw * 0.48f);
	if (panelW > maxW && maxW >= 360.0f) panelW = maxW;
	if (panelW > fsw) panelW = fsw;
	const float panelX = floorf(fsw - panelW);

	out.panelRect  = { panelX, 0.0f, panelW, fsh };
	const float headerH = Sc(56.0f, s);
	out.headerRect = { panelX, 0.0f, panelW, headerH };
	out.footerRect = { panelX, fsh, panelW, 0.0f };

	const float innerX = panelX + out.padX;
	const float innerW = panelW - out.padX * 2.0f;
	const float infoSz = Sc(17.0f, s);

	const float tabH = Sc(34.0f, s);
	const float tabY = headerH;
	const float tabW = innerW / static_cast<float>(kTabCount);
	for (int32_t t = 0; t < kTabCount; ++t) {
		const float tx0 = innerX + floorf(tabW * static_cast<float>(t));
		const float tx1 = (t + 1 == kTabCount)
			? (innerX + innerW)
			: (innerX + floorf(tabW * static_cast<float>(t + 1)));
		out.tabRect[t] = { tx0, tabY, tx1 - tx0, tabH };
	}

	float curY = tabY + tabH + Sc(10.0f, s);
	bool firstVisible = true;
	for (int32_t i = 0; i < kSettingCount; ++i) {
		const SettingDescriptor &d = kSettings[i];
		RowLayout &rl = out.rows[i];
		rl.visible = (static_cast<int32_t>(d.tab) == activeTab);
		if (!rl.visible) continue;

		if (d.sectionRu != nullptr) {
			if (!firstVisible) curY += Sc(16.0f, s);
			rl.hasSectionBefore = true;
			rl.sectionY = curY;
			curY += Sc(22.0f, s);
		}
		firstVisible = false;

		int32_t segCount = 0;
		if (d.kind == ControlKind::Segment2) segCount = 2;
		else if (d.kind == ControlKind::Segment3) segCount = 3;
		else if (d.kind == ControlKind::Segment4) segCount = 4;
		else if (d.kind == ControlKind::Segment5) segCount = 5;

		float rowH = Sc(42.0f, s);
		if (d.kind == ControlKind::SliderInt) rowH = Sc(56.0f, s);
		else if (d.kind == ControlKind::ActionReset) {
			curY += Sc(10.0f, s);
			rowH = Sc(38.0f, s);
		}

		rl.rowRect = { panelX + Sc(10.0f, s), curY, panelW - Sc(20.0f, s), rowH };
		rl.labelX  = innerX;

		const float fallbackW = Sc(180.0f, s);
		const float lblW = (labelWidths && labelWidths[i] > 4.0f) ? labelWidths[i] : fallbackW;

		if (d.kind == ControlKind::Toggle || d.kind == ControlKind::Keybind) {
			rl.labelY = curY + Sc(11.0f, s);
			const float togW = Sc(136.0f, s);
			const float togH = Sc(28.0f, s);
			rl.toggleRect = {
				innerX + innerW - togW,
				curY + floorf((rowH - togH) * 0.5f),
				togW, togH
			};
			const float maxInfoX = rl.toggleRect.x - infoSz - Sc(10.0f, s);
			float ix = innerX + lblW + Sc(9.0f, s);
			if (ix > maxInfoX) ix = maxInfoX;
			rl.infoRect = { ix, curY + floorf((rowH - infoSz) * 0.5f), infoSz, infoSz };
		} else if (d.kind == ControlKind::SliderInt) {
			rl.labelY = curY + Sc(6.0f, s);
			const float inpW = Sc(74.0f, s);
			const float inpH = Sc(26.0f, s);
			rl.inputRect = {
				innerX + innerW - inpW,
				curY + Sc(4.0f, s),
				inpW, inpH
			};
			const float maxInfoX = rl.inputRect.x - infoSz - Sc(10.0f, s);
			float ix = innerX + lblW + Sc(9.0f, s);
			if (ix > maxInfoX) ix = maxInfoX;
			rl.infoRect = { ix, rl.inputRect.y + floorf((inpH - infoSz) * 0.5f), infoSz, infoSz };

			const float trackH = Sc(6.0f, s);
			const float trackY = curY + Sc(38.0f, s);
			rl.trackRect    = { innerX, trackY, innerW, trackH };
			rl.trackHitRect = { innerX - Sc(4.0f, s), curY + Sc(28.0f, s), innerW + Sc(8.0f, s), Sc(26.0f, s) };
		} else if (segCount > 0) {
			rl.labelY = curY + Sc(11.0f, s);
			float grpW = Sc(136.0f, s);
			if (segCount == 3)      grpW = Sc(224.0f, s);
			else if (segCount == 4) grpW = Sc(236.0f, s);
			else if (segCount == 5) grpW = Sc(256.0f, s);
			const float maxGrpW = floorf(innerW * 0.58f);
			if (grpW > maxGrpW) grpW = maxGrpW;
			const float grpH = Sc(28.0f, s);
			rl.segGroupRect = {
				innerX + innerW - grpW,
				curY + floorf((rowH - grpH) * 0.5f),
				grpW, grpH
			};
			const float segW = grpW / static_cast<float>(segCount);
			for (int32_t k = 0; k < segCount; ++k) {
				const float sx0 = rl.segGroupRect.x + floorf(segW * static_cast<float>(k));
				const float sx1 = (k + 1 == segCount)
					? (rl.segGroupRect.x + grpW)
					: (rl.segGroupRect.x + floorf(segW * static_cast<float>(k + 1)));
				rl.segRect[k] = { sx0, rl.segGroupRect.y, sx1 - sx0, grpH };
			}
			const float maxInfoX = rl.segGroupRect.x - infoSz - Sc(10.0f, s);
			float ix = innerX + lblW + Sc(8.0f, s);
			if (ix > maxInfoX) ix = maxInfoX;
			rl.infoRect = { ix, curY + floorf((rowH - infoSz) * 0.5f), infoSz, infoSz };
		} else if (d.kind == ControlKind::ActionReset) {
			rl.actionRect = { innerX, curY, innerW, rowH };
			rl.labelY = curY + Sc(9.0f, s);
			rl.infoRect = { 0.0f, 0.0f, 0.0f, 0.0f };
		}

		curY += rowH + Sc(2.0f, s);
	}
}

const char *GetTabLabel(int32_t tabIdx, uint8_t lang)
{
	switch (tabIdx) {
	case 0:  return PickLang(lang, "Общие",   "General",  "常规");
	case 1:  return PickLang(lang, "Графика", "Graphics", "画质");
	case 2:  return "HUD";
	default: return "";
	}
}

const SettingDescriptor &GetSettingDesc(int32_t row)
{
	if (row < 0 || row >= kSettingCount) return kSettings[0];
	return kSettings[row];
}

const char *GetSegmentLabel(int32_t row, int32_t segIdx, uint8_t lang)
{
	switch (static_cast<SettingId>(row)) {
	case SettingId::ActiveProfile:
		if (segIdx == 0) return PickLang(lang, "Макс FPS", "MaxFPS",   "高帧率");
		if (segIdx == 1) return PickLang(lang, "Баланс",   "Balanced", "均衡");
		return PickLang(lang, "Качество", "Quality", "画质");
	case SettingId::Language:
		return (segIdx == 0) ? "RU" : ((segIdx == 1) ? "EN" : "ZH");
	case SettingId::ForceAniso:
		if (segIdx == 0) return PickLang(lang, "Авто", "Auto", "自动");
		if (segIdx == 1) return "4x";
		if (segIdx == 2) return "8x";
		return "16x";
	case SettingId::ForceMsaa:
		if (segIdx == 0) return PickLang(lang, "Авто", "Auto", "自动");
		if (segIdx == 1) return PickLang(lang, "Выкл", "Off",  "关");
		if (segIdx == 2) return "2x";
		if (segIdx == 3) return "4x";
		return "8x";
	case SettingId::AmbientOcclusion:
		if (segIdx == 0) return PickLang(lang, "Выкл",  "Off",  "关");
		if (segIdx == 1) return PickLang(lang, "Сред.", "Med",  "中");
		return PickLang(lang, "Высок.", "High", "高");
	case SettingId::HudPosition:
		if (segIdx == 0) return PickLang(lang, "Низ Ц",  "BotC", "下中");
		if (segIdx == 1) return PickLang(lang, "Низ П",  "BotR", "下右");
		if (segIdx == 2) return PickLang(lang, "Верх Л", "TopL", "上左");
		return PickLang(lang, "Верх П", "TopR", "上右");
	default:
		return "";
	}
}

bool IsSettingSigned(int32_t row)
{
	return static_cast<SettingId>(row) == SettingId::ColorVibrance;
}

bool IsSettingValueNeutral(int32_t row)
{
	switch (static_cast<SettingId>(row)) {
	case SettingId::MaxFps:        return GetMaxFps() == 0u;
	case SettingId::SimHz:         return g_cfg.simHz == 0u;
	case SettingId::PedTickHz:     return g_cfg.pedTickHz == 0u;
	case SettingId::BackgroundFps: return g_cfg.backgroundFps == 0u;
	case SettingId::CasStrength:   return g_cfg.casStrength == 0u;
	case SettingId::ColorVibrance: return g_cfg.colorVibrance == 0;
	case SettingId::ColorContrast: return g_cfg.colorContrast == 100u;
	case SettingId::ColorGamma:    return g_cfg.colorGamma == 100u;
	default:                       return false;
	}
}

bool GetSettingBool(int32_t row)
{
	switch (static_cast<SettingId>(row)) {
	case SettingId::CameraInterp:        return g_cfg.cameraInterp;
	case SettingId::AdaptiveCrowd:       return g_cfg.adaptiveCrowd;
	case SettingId::ExclusiveFullscreen: return g_cfg.exclusiveFullscreen;
	case SettingId::HudEnabled:          return g_cfg.hudEnabled;
	case SettingId::HudCompact:          return g_cfg.hudCompact;
	case SettingId::HudGraph:            return g_cfg.hudGraph;
	case SettingId::HudClock:            return g_cfg.hudClock;
	default:                             return false;
	}
}

int32_t GetSettingInt(int32_t row)
{
	switch (static_cast<SettingId>(row)) {
	case SettingId::MaxFps:        return static_cast<int32_t>(GetMaxFps());
	case SettingId::SimHz:         return static_cast<int32_t>(g_cfg.simHz);
	case SettingId::PedTickHz:     return static_cast<int32_t>(g_cfg.pedTickHz);
	case SettingId::BackgroundFps: return static_cast<int32_t>(g_cfg.backgroundFps);
	case SettingId::CasStrength:   return static_cast<int32_t>(g_cfg.casStrength);
	case SettingId::ColorVibrance: return g_cfg.colorVibrance;
	case SettingId::ColorContrast: return static_cast<int32_t>(g_cfg.colorContrast);
	case SettingId::ColorGamma:    return static_cast<int32_t>(g_cfg.colorGamma);
	default:                       return 0;
	}
}

uint32_t GetSettingUint(int32_t row)
{
	const int32_t v = GetSettingInt(row);
	return (v > 0) ? static_cast<uint32_t>(v) : 0u;
}

int32_t GetSettingSegmentIndex(int32_t row)
{
	switch (static_cast<SettingId>(row)) {
	case SettingId::ActiveProfile:
		return static_cast<int32_t>((g_cfg.activeProfile <= 2u) ? g_cfg.activeProfile : 1u);
	case SettingId::Language:
		return static_cast<int32_t>((g_cfg.language <= 2u) ? g_cfg.language : 0u);
	case SettingId::ForceAniso:
		if (g_cfg.forceAniso == 0u) return 0;
		if (g_cfg.forceAniso <= 4u) return 1;
		if (g_cfg.forceAniso <= 8u) return 2;
		return 3;
	case SettingId::ForceMsaa:
		if (g_cfg.forceMsaa == 0u) return 0;
		if (g_cfg.forceMsaa == 1u) return 1;
		if (g_cfg.forceMsaa <= 2u) return 2;
		if (g_cfg.forceMsaa <= 4u) return 3;
		return 4;
	case SettingId::AmbientOcclusion:
		return static_cast<int32_t>((g_cfg.ambientOcclusion <= 2u) ? g_cfg.ambientOcclusion : 2u);
	case SettingId::HudPosition:
		return static_cast<int32_t>((g_cfg.hudPosition <= 3u) ? g_cfg.hudPosition : 0u);
	default:
		return 0;
	}
}

void FormatSettingNumericDisplay(int32_t row, char *out, size_t cap, uint8_t lang)
{
	if (!out || cap == 0u) return;
	const int32_t v = GetSettingInt(row);
	switch (static_cast<SettingId>(row)) {
	case SettingId::MaxFps:
		if (v <= 0) _snprintf_s(out, cap, _TRUNCATE, "%s", "∞");
		else        _snprintf_s(out, cap, _TRUNCATE, "%d", v);
		return;
	case SettingId::SimHz:
		if (v <= 0) _snprintf_s(out, cap, _TRUNCATE, "1:1");
		else        _snprintf_s(out, cap, _TRUNCATE, "%d", v);
		return;
	case SettingId::PedTickHz:
	case SettingId::BackgroundFps:
		if (v <= 0) _snprintf_s(out, cap, _TRUNCATE, "%s", PickLang(lang, "Выкл", "Off", "关闭"));
		else        _snprintf_s(out, cap, _TRUNCATE, "%d", v);
		return;
	case SettingId::CasStrength:
	case SettingId::ColorContrast:
	case SettingId::ColorGamma:
		_snprintf_s(out, cap, _TRUNCATE, "%d%%", v);
		return;
	case SettingId::ColorVibrance:
		if (v > 0) _snprintf_s(out, cap, _TRUNCATE, "+%d", v);
		else       _snprintf_s(out, cap, _TRUNCATE, "%d", v);
		return;
	default:
		out[0] = '\0';
		return;
	}
}

void FormatSettingNumericEditSeed(int32_t row, char *out, size_t cap)
{
	if (!out || cap == 0u) return;
	_snprintf_s(out, cap, _TRUNCATE, "%d", GetSettingInt(row));
}

float SettingIntToSliderFrac(int32_t row, int32_t val)
{
	const SettingId id = static_cast<SettingId>(row);
	const uint32_t uv = (val > 0) ? static_cast<uint32_t>(val) : 0u;
	switch (id) {
	case SettingId::MaxFps:
		return MapValToStops(uv, kFpsStops, sizeof(kFpsStops) / sizeof(kFpsStops[0]));
	case SettingId::SimHz:
		return MapValToStops(uv, kSimStops, sizeof(kSimStops) / sizeof(kSimStops[0]));
	case SettingId::PedTickHz:
		return MapValToStops(uv, kPedStops, sizeof(kPedStops) / sizeof(kPedStops[0]));
	case SettingId::BackgroundFps:
		return MapValToStops(uv, kBgFpsStops, sizeof(kBgFpsStops) / sizeof(kBgFpsStops[0]));
	case SettingId::CasStrength:
	case SettingId::ColorVibrance:
	case SettingId::ColorContrast:
	case SettingId::ColorGamma: {
		const SettingDescriptor &d = GetSettingDesc(row);
		const float span = static_cast<float>(d.maxVal - d.minVal);
		if (span <= 0.0f) return 0.0f;
		float f = static_cast<float>(val - d.minVal) / span;
		if (f < 0.0f) f = 0.0f;
		if (f > 1.0f) f = 1.0f;
		return f;
	}
	default:
		return 0.0f;
	}
}

int32_t SettingSliderFracToInt(int32_t row, float frac)
{
	if (frac < 0.0f) frac = 0.0f;
	if (frac > 1.0f) frac = 1.0f;
	const SettingId id = static_cast<SettingId>(row);
	switch (id) {
	case SettingId::MaxFps:
		return static_cast<int32_t>(MapStopsToVal(frac, kFpsStops, sizeof(kFpsStops) / sizeof(kFpsStops[0]), 5u));
	case SettingId::SimHz:
		return static_cast<int32_t>(MapStopsToVal(frac, kSimStops, sizeof(kSimStops) / sizeof(kSimStops[0]), 5u));
	case SettingId::PedTickHz:
		return static_cast<int32_t>(MapStopsToVal(frac, kPedStops, sizeof(kPedStops) / sizeof(kPedStops[0]), 5u));
	case SettingId::BackgroundFps:
		return static_cast<int32_t>(MapStopsToVal(frac, kBgFpsStops, sizeof(kBgFpsStops) / sizeof(kBgFpsStops[0]), 5u));
	case SettingId::CasStrength:
	case SettingId::ColorVibrance:
	case SettingId::ColorContrast:
	case SettingId::ColorGamma: {
		const SettingDescriptor &d = GetSettingDesc(row);
		const float raw = static_cast<float>(d.minVal) + frac * static_cast<float>(d.maxVal - d.minVal);
		int32_t v = static_cast<int32_t>(floorf(raw + 0.5f));
		if (id == SettingId::ColorVibrance && v >= -2 && v <= 2) v = 0;
		else if ((id == SettingId::ColorContrast || id == SettingId::ColorGamma) && v >= 98 && v <= 102) v = 100;
		if (v < d.minVal) v = d.minVal;
		if (v > d.maxVal) v = d.maxVal;
		return v;
	}
	default:
		return 0;
	}
}

float SettingValueToSliderFrac(int32_t row, uint32_t val)
{
	return SettingIntToSliderFrac(row, static_cast<int32_t>(val));
}

uint32_t SettingSliderFracToValue(int32_t row, float frac)
{
	const int32_t v = SettingSliderFracToInt(row, frac);
	return (v > 0) ? static_cast<uint32_t>(v) : 0u;
}

void ApplySettingToggle(int32_t row, bool persistNow)
{
	switch (static_cast<SettingId>(row)) {
	case SettingId::CameraInterp:
		g_cfg.cameraInterp = !g_cfg.cameraInterp;
		LogInfo("OverlayMenu: CameraInterp=%d", g_cfg.cameraInterp ? 1 : 0);
		break;
	case SettingId::AdaptiveCrowd:
		g_cfg.adaptiveCrowd = !g_cfg.adaptiveCrowd;
		LogInfo("OverlayMenu: AdaptiveCrowd=%d", g_cfg.adaptiveCrowd ? 1 : 0);
		break;
	case SettingId::ExclusiveFullscreen:
		g_cfg.exclusiveFullscreen = !g_cfg.exclusiveFullscreen;
		if (g_cfg.exclusiveFullscreen) g_cfg.borderless = false;
		LogInfo("OverlayMenu: ExclusiveFullscreen=%d", g_cfg.exclusiveFullscreen ? 1 : 0);
		break;
	case SettingId::HudEnabled:
		g_cfg.hudEnabled = !g_cfg.hudEnabled;
		UiSetHudVisible(g_cfg.hudEnabled);
		LogInfo("OverlayMenu: HudEnabled=%d", g_cfg.hudEnabled ? 1 : 0);
		break;
	case SettingId::HudCompact:
		g_cfg.hudCompact = !g_cfg.hudCompact;
		LogInfo("OverlayMenu: HudCompact=%d", g_cfg.hudCompact ? 1 : 0);
		break;
	case SettingId::HudGraph:
		g_cfg.hudGraph = !g_cfg.hudGraph;
		LogInfo("OverlayMenu: HudGraph=%d", g_cfg.hudGraph ? 1 : 0);
		break;
	case SettingId::HudClock:
		g_cfg.hudClock = !g_cfg.hudClock;
		LogInfo("OverlayMenu: HudClock=%d", g_cfg.hudClock ? 1 : 0);
		break;
	default:
		return;
	}
	if (persistNow) SaveConfig();
}

void ApplySettingSegment(int32_t row, int32_t segIdx, bool persistNow)
{
	switch (static_cast<SettingId>(row)) {
	case SettingId::ActiveProfile:
		if (segIdx < 0) segIdx = 0;
		if (segIdx > 2) segIdx = 2;
		ApplyPresetProfile(static_cast<uint32_t>(segIdx));
		LogInfo("OverlayMenu: ActiveProfile=%u", g_cfg.activeProfile);
		return;
	case SettingId::Language:
		if (segIdx < 0) segIdx = 0;
		if (segIdx > 2) segIdx = 2;
		g_cfg.language = static_cast<uint8_t>(segIdx);
		g_cfg.english  = (g_cfg.language == 1u);
		LogInfo("OverlayMenu: Language=%s", (g_cfg.language == 2u) ? "ZH" : (g_cfg.language == 1u ? "EN" : "RU"));
		break;
	case SettingId::ForceAniso: {
		static constexpr uint32_t kAnisoMap[4] = { 0u, 4u, 8u, 16u };
		if (segIdx < 0) segIdx = 0;
		if (segIdx > 3) segIdx = 3;
		g_cfg.forceAniso = kAnisoMap[segIdx];
		LogInfo("OverlayMenu: ForceAniso=%u", g_cfg.forceAniso);
		break;
	}
	case SettingId::ForceMsaa: {
		static constexpr uint32_t kMsaaMap[5] = { 0u, 1u, 2u, 4u, 8u };
		if (segIdx < 0) segIdx = 0;
		if (segIdx > 4) segIdx = 4;
		g_cfg.forceMsaa = kMsaaMap[segIdx];
		LogInfo("OverlayMenu: ForceMsaa=%u", g_cfg.forceMsaa);
		break;
	}
	case SettingId::AmbientOcclusion:
		if (segIdx < 0) segIdx = 0;
		if (segIdx > 2) segIdx = 2;
		g_cfg.ambientOcclusion = static_cast<uint32_t>(segIdx);
		LogInfo("OverlayMenu: AmbientOcclusion=%u", g_cfg.ambientOcclusion);
		break;
	case SettingId::HudPosition:
		if (segIdx < 0) segIdx = 0;
		if (segIdx > 3) segIdx = 3;
		g_cfg.hudPosition = static_cast<uint32_t>(segIdx);
		LogInfo("OverlayMenu: HudPosition=%u", g_cfg.hudPosition);
		break;
	default:
		return;
	}
	if (persistNow) SaveConfig();
}

void ApplySettingInt(int32_t row, int32_t val, bool persistNow)
{
	const SettingDescriptor &d = GetSettingDesc(row);
	if (d.allowZeroOff) {
		if (val <= 0) {
			val = 0;
		} else {
			if (val < d.minVal) val = d.minVal;
			if (val > d.maxVal) val = d.maxVal;
		}
	} else {
		if (val < d.minVal) val = d.minVal;
		if (val > d.maxVal) val = d.maxVal;
	}
	switch (static_cast<SettingId>(row)) {
	case SettingId::MaxFps:
		SetMaxFps(static_cast<uint32_t>(val), persistNow);
		if (persistNow) LogInfo("OverlayMenu: MaxFps=%d", val);
		break;
	case SettingId::SimHz:
		g_cfg.simHz = static_cast<uint32_t>(val);
		if (persistNow) { SaveConfig(); LogInfo("OverlayMenu: SimHz=%d", val); }
		break;
	case SettingId::PedTickHz:
		g_cfg.pedTickHz = static_cast<uint32_t>(val);
		if (persistNow) { SaveConfig(); LogInfo("OverlayMenu: PedTick=%d", val); }
		break;
	case SettingId::BackgroundFps:
		g_cfg.backgroundFps = static_cast<uint32_t>(val);
		if (persistNow) { SaveConfig(); LogInfo("OverlayMenu: BackgroundFps=%d", val); }
		break;
	case SettingId::CasStrength:
		g_cfg.casStrength = static_cast<uint32_t>(val);
		if (persistNow) { SaveConfig(); LogInfo("OverlayMenu: CasStrength=%d", val); }
		break;
	case SettingId::ColorVibrance:
		g_cfg.colorVibrance = val;
		if (persistNow) { SaveConfig(); LogInfo("OverlayMenu: ColorVibrance=%d", val); }
		break;
	case SettingId::ColorContrast:
		g_cfg.colorContrast = static_cast<uint32_t>(val);
		if (persistNow) { SaveConfig(); LogInfo("OverlayMenu: ColorContrast=%d", val); }
		break;
	case SettingId::ColorGamma:
		g_cfg.colorGamma = static_cast<uint32_t>(val);
		if (persistNow) { SaveConfig(); LogInfo("OverlayMenu: ColorGamma=%d", val); }
		break;
	default:
		break;
	}
}

void ApplySettingUint(int32_t row, uint32_t val, bool persistNow)
{
	const int32_t clamped = (val > 100000u) ? 100000 : static_cast<int32_t>(val);
	ApplySettingInt(row, clamped, persistNow);
}

bool CommitSettingNumericText(int32_t row, const char *text, bool persistNow)
{
	if (!text || !text[0]) return false;
	char *end = nullptr;
	if (IsSettingSigned(row)) {
		const long raw = strtol(text, &end, 10);
		if (end == text) return false;
		const int32_t val = (raw < -100000l) ? -100000 : ((raw > 100000l) ? 100000 : static_cast<int32_t>(raw));
		ApplySettingInt(row, val, persistNow);
		return true;
	}
	const unsigned long raw = strtoul(text, &end, 10);
	if (end == text) return false;
	const int32_t val = static_cast<int32_t>((raw > 100000ul) ? 100000ul : raw);
	ApplySettingInt(row, val, persistNow);
	return true;
}

void StepSettingWheel(int32_t row, int32_t wheelDeltaSteps, bool persistNow)
{
	if (wheelDeltaSteps == 0) return;
	const SettingDescriptor &d = GetSettingDesc(row);
	if (d.kind != ControlKind::SliderInt) return;
	const int32_t cur = GetSettingInt(row);
	int32_t next = cur;
	if (d.allowZeroOff) {
		if (cur == 0) {
			next = (wheelDeltaSteps > 0) ? d.minVal : 0;
		} else {
			next += wheelDeltaSteps * d.wheelStep;
			if (next < d.minVal) next = 0;
			else if (next > d.maxVal) next = d.maxVal;
		}
	} else {
		next += wheelDeltaSteps * d.wheelStep;
		if (next < d.minVal) next = d.minVal;
		if (next > d.maxVal) next = d.maxVal;
	}
	ApplySettingInt(row, next, persistNow);
}

void PublishDrawerRenderState(const DrawerRenderState &st)
{
	AcquireSRWLockExclusive(&g_stateLock);
	g_renderState = st;
	ReleaseSRWLockExclusive(&g_stateLock);
}

void ReadDrawerRenderState(DrawerRenderState &out)
{
	AcquireSRWLockShared(&g_stateLock);
	out = g_renderState;
	ReleaseSRWLockShared(&g_stateLock);
}

void SetOverlaySwapSize(uint32_t sw, uint32_t sh)
{
	g_swapW.store(sw, std::memory_order_relaxed);
	g_swapH.store(sh, std::memory_order_relaxed);
}

void GetOverlaySwapSize(uint32_t &sw, uint32_t &sh)
{
	sw = g_swapW.load(std::memory_order_relaxed);
	sh = g_swapH.load(std::memory_order_relaxed);
}

void SetOverlayLabelWidths(const float widths[kSettingCount], uint32_t sw, uint32_t sh)
{
	AcquireSRWLockExclusive(&g_lblLock);
	memcpy(g_lblWidths, widths, sizeof(g_lblWidths));
	g_lblSw = sw;
	g_lblSh = sh;
	ReleaseSRWLockExclusive(&g_lblLock);
}

bool GetOverlayLabelWidths(float outWidths[kSettingCount], uint32_t sw, uint32_t sh)
{
	AcquireSRWLockShared(&g_lblLock);
	const bool ok = (g_lblSw == sw && g_lblSh == sh && g_lblSw > 0u);
	if (ok) memcpy(outWidths, g_lblWidths, sizeof(g_lblWidths));
	ReleaseSRWLockShared(&g_lblLock);
	return ok;
}

} // namespace mc::ui
