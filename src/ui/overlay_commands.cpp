#include "overlay_controller.h"
#include "../core/config.h"
#include "../core/debug_session.h"
#include "../core/log.h"
#include "../core/samp_detect.h"
#include "../core/telemetry.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace mc::ui {

namespace {

bool MatchesTok(const char *s, const char *tok)
{
	const size_t n = strlen(tok);
	return _strnicmp(s, tok, n) == 0 && (s[n] == '\0' || s[n] == ' ' || s[n] == '\t');
}

const char *AfterCmd(const char *arg, const char *cmd)
{
	const size_t n = strlen(cmd);
	if (_strnicmp(arg, cmd, n) != 0) return nullptr;
	if (arg[n] != '\0' && arg[n] != ' ' && arg[n] != '\t') return nullptr;
	const char *sub = arg + n;
	while (*sub == ' ' || *sub == '\t') ++sub;
	return sub;
}

void SendMcCommandList()
{
	char line[256]{};
	if (g_cfg.language != 0u) {
		SendSampChatInfo("{FF6EC7}=== ModernCore 1.3 beta unstable Commands ===");
		_snprintf_s(line, sizeof(line), _TRUNCATE, "{FF6EC7}%s {CCCCCC}- open settings menu | {FF6EC7}/mc hud {CCCCCC}- toggle HUD | {FF6EC7}/mc lang {FFFFFF}[ru|en|zh] {CCCCCC}| {FF6EC7}/mc reset", g_cfg.hudToggleKeyName);
		SendSampChatInfo(line);
		SendSampChatInfo("{FF6EC7}/mc fps {FFFFFF}<0|10-10000> {CCCCCC}- FPS limit (0 = unlimited)");
		SendSampChatInfo("{FF6EC7}/mc tick {FFFFFF}<0|20-1000> {CCCCCC}- Sim tickrate (100 default, 60-100 recommended for PvP)");
		SendSampChatInfo("{FF6EC7}/mc pedtick {FFFFFF}<0|20-1000> {CCCCCC}- Local player & car physics tickrate (100 default, 0 = off; alias: /mc cbug)");
		SendSampChatInfo("{FF6EC7}/mc ao {FFFFFF}<0|1|2> {CCCCCC}- Ambient Occlusion HBAO+ (0=off, 1=med, 2=high)");
		SendSampChatInfo("{FF6EC7}/mc cam {FFFFFF}[0|1] {CCCCCC}- 0ms RawInput camera + GPU motion interp | {FF6EC7}/mc fse {FFFFFF}[0|1] {CCCCCC}- Exclusive Fullscreen");
		SendSampChatInfo("{FF6EC7}/mc profile {FFFFFF}<fps|bal|hq> {CCCCCC}| {FF6EC7}/mc af {FFFFFF}<0|4|8|16> {CCCCCC}| {FF6EC7}/mc msaa {FFFFFF}<0|1|2|4|8>");
		SendSampChatInfo("{FF6EC7}/mc cas {FFFFFF}<0-100> {CCCCCC}| {FF6EC7}/mc vib {FFFFFF}<-50..100> {CCCCCC}| {FF6EC7}/mc bgfps {FFFFFF}<0|10-60>");
		SendSampChatInfo("{FF6EC7}/mc crowd {FFFFFF}[0|1] {CCCCCC}- crowd throttle | {FF6EC7}/mc hudpos {FFFFFF}<bc|br|tl|tr> {CCCCCC}- HUD position");
		SendSampChatInfo("{FF6EC7}/mc debug {FFFFFF}[sec] [note] {CCCCCC}- deep debug + upload to server (e.g. /mc debug 30)");
		SendSampChatInfo("{FF6EC7}=== ModernCore 1.3 beta unstable Commands ===");
	} else {
		SendSampChatInfo("{FF6EC7}=== Команды ModernCore 1.3 beta unstable ===");
		_snprintf_s(line, sizeof(line), _TRUNCATE, "{FF6EC7}%s {CCCCCC}- меню настроек | {FF6EC7}/mc hud {CCCCCC}- скрыть/показать HUD | {FF6EC7}/mc lang {FFFFFF}[ru|en|zh] {CCCCCC}| {FF6EC7}/mc reset", g_cfg.hudToggleKeyName);
		SendSampChatInfo(line);
		SendSampChatInfo("{FF6EC7}/mc fps {FFFFFF}<0|10-10000> {CCCCCC}- лимит FPS (0 = без лимита)");
		SendSampChatInfo("{FF6EC7}/mc tick {FFFFFF}<0|20-1000> {CCCCCC}- тики мира (100 дефолт, 60-100 для PvP/каптов)");
		SendSampChatInfo("{FF6EC7}/mc pedtick {FFFFFF}<0|20-1000> {CCCCCC}- тики физики персонажа/авто/стрельбы (100 дефолт, 0 = выкл; алиас: /mc cbug)");
		SendSampChatInfo("{FF6EC7}/mc ao {FFFFFF}<0|1|2> {CCCCCC}- Ambient Occlusion HBAO+ (0=выкл, 1=средний, 2=высокий)");
		SendSampChatInfo("{FF6EC7}/mc cam {FFFFFF}[0|1] {CCCCCC}- 0ms камера + GPU интерполяция | {FF6EC7}/mc fse {FFFFFF}[0|1] {CCCCCC}- Exclusive Fullscreen");
		SendSampChatInfo("{FF6EC7}/mc profile {FFFFFF}<fps|bal|hq> {CCCCCC}- профиль | {FF6EC7}/mc af {FFFFFF}<0|4|8|16> {CCCCCC}| {FF6EC7}/mc msaa {FFFFFF}<0|1|2|4|8>");
		SendSampChatInfo("{FF6EC7}/mc cas {FFFFFF}<0-100> {CCCCCC}- резкость | {FF6EC7}/mc vib {FFFFFF}<-50..100> {CCCCCC}- насыщенность | {FF6EC7}/mc bgfps {FFFFFF}<0|10-60>");
		SendSampChatInfo("{FF6EC7}/mc crowd {FFFFFF}[0|1] {CCCCCC}- авто-толпа | {FF6EC7}/mc hudpos {FFFFFF}<bc|br|tl|tr> {CCCCCC}- позиция HUD");
		SendSampChatInfo("{FF6EC7}/mc debug {FFFFFF}[сек] [описание] {CCCCCC}- полный дебаг + отправка на сервер (напр. /mc debug 30)");
		SendSampChatInfo("{FF6EC7}=== Команды ModernCore 1.3 beta unstable ===");
	}
}

void __cdecl hkCmdMc(const char *arg)
{
	if (arg) {
		while (*arg == ' ' || *arg == '\t') ++arg;
	}
	LogInfo("SampCmd: /mc '%s'", arg ? arg : "");
	if (!arg || arg[0] == '\0' || _stricmp(arg, "help") == 0) {
		SendMcCommandList();
		return;
	}
	if (_stricmp(arg, "menu") == 0) {
		ToggleOverlayMenu();
		return;
	}
	if ((_strnicmp(arg, "ao", 2) == 0 && (arg[2] == '\0' || arg[2] == ' ' || arg[2] == '\t')) ||
	    (_strnicmp(arg, "ambient", 7) == 0 && (arg[7] == '\0' || arg[7] == ' ' || arg[7] == '\t'))) {
		const char *sub = (_strnicmp(arg, "ambient", 7) == 0) ? (arg + 7) : (arg + 2);
		while (*sub == ' ' || *sub == '\t') ++sub;
		auto aoLabel = [](uint32_t v) -> const char * {
			if (g_cfg.english) return (v == 0u) ? "OFF (0)" : ((v == 1u) ? "MEDIUM (1)" : "HIGH / NVIDIA HQ (2)");
			return (v == 0u) ? "ВЫКЛ (0)" : ((v == 1u) ? "СРЕДНИЙ (1)" : "ВЫСОКИЙ / NVIDIA HQ (2)");
		};
		char msg[208]{};
		if (*sub == '\0') {
			_snprintf_s(msg, sizeof(msg), _TRUNCATE, "{FF6EC7}<ModernCore> {FFFFFF}Ambient Occlusion: {A8FFB0}%s {CCCCCC}(/mc ao <0 | 1 | 2>)", aoLabel(g_cfg.ambientOcclusion));
			SendSampChatInfo(msg);
			return;
		}
		uint32_t nextAo = 99u;
		if (_stricmp(sub, "0") == 0 || _stricmp(sub, "off") == 0)                                     nextAo = 0u;
		else if (_stricmp(sub, "1") == 0 || _stricmp(sub, "med") == 0 || _stricmp(sub, "medium") == 0) nextAo = 1u;
		else if (_stricmp(sub, "2") == 0 || _stricmp(sub, "high") == 0 || _stricmp(sub, "hq") == 0)    nextAo = 2u;
		if (nextAo > 2u) {
			SendSampChatInfo("{FF6EC7}<ModernCore> {FFFFFF}Usage: {CCCCCC}/mc ao <0 (off) | 1 (medium) | 2 (high)>");
			return;
		}
		g_cfg.ambientOcclusion = nextAo;
		SaveConfig();
		_snprintf_s(msg, sizeof(msg), _TRUNCATE, "{FF6EC7}<ModernCore> {FFFFFF}Ambient Occlusion: {A8FFB0}%s", aoLabel(g_cfg.ambientOcclusion));
		SendSampChatInfo(msg);
		LogInfo("Overlay: user set AmbientOcclusion=%u via /mc ao", g_cfg.ambientOcclusion);
		return;
	}
	if (_strnicmp(arg, "fse", 3) == 0 && (arg[3] == '\0' || arg[3] == ' ' || arg[3] == '\t')) {
		const char *p = arg + 3;
		while (*p == ' ' || *p == '\t') ++p;
		if (*p == '0')      g_cfg.exclusiveFullscreen = false;
		else if (*p == '1') g_cfg.exclusiveFullscreen = true;
		else                g_cfg.exclusiveFullscreen = !g_cfg.exclusiveFullscreen;
		if (g_cfg.exclusiveFullscreen) g_cfg.borderless = false;
		SaveConfig();
		char msg[180]{};
		_snprintf_s(msg, sizeof(msg), _TRUNCATE, "{FF6EC7}<ModernCore> {FFFFFF}True Exclusive Fullscreen: {A8FFB0}%s {CCCCCC}(/mc fse)", g_cfg.exclusiveFullscreen ? "ON" : "OFF");
		SendSampChatInfo(msg);
		LogInfo("Overlay: user set ExclusiveFullscreen=%d via /mc fse", g_cfg.exclusiveFullscreen ? 1 : 0);
		return;
	}
	if (_strnicmp(arg, "cam", 3) == 0 && (arg[3] == '\0' || arg[3] == ' ' || arg[3] == '\t')) {
		const char *p = arg + 3;
		while (*p == ' ' || *p == '\t') ++p;
		if (*p == '0')      g_cfg.cameraInterp = false;
		else if (*p == '1') g_cfg.cameraInterp = true;
		else                g_cfg.cameraInterp = !g_cfg.cameraInterp;
		SaveConfig();
		char msg[180]{};
		_snprintf_s(msg, sizeof(msg), _TRUNCATE, "{FF6EC7}<ModernCore> {FFFFFF}0ms Camera + Sub-Tick Motion: {A8FFB0}%s {CCCCCC}(/mc cam)", g_cfg.cameraInterp ? "ON" : "OFF");
		SendSampChatInfo(msg);
		LogInfo("Overlay: user set CameraInterp=%d via /mc cam", g_cfg.cameraInterp ? 1 : 0);
		return;
	}
	if (const char *sub = AfterCmd(arg, "profile")) {
		auto profName = [](uint32_t p) -> const char * {
			return (p == 0u) ? "MaxFPS (0)" : ((p == 2u) ? "Quality (2)" : "Balanced (1)");
		};
		char msg[192]{};
		if (*sub == '\0') {
			_snprintf_s(msg, sizeof(msg), _TRUNCATE, "{FF6EC7}<ModernCore> {FFFFFF}Profile: {A8FFB0}%s {CCCCCC}(/mc profile <0|fps | 1|bal | 2|hq>)", profName(g_cfg.activeProfile));
			SendSampChatInfo(msg);
			return;
		}
		uint32_t nextProf = 99u;
		if (MatchesTok(sub, "0") || MatchesTok(sub, "fps") || MatchesTok(sub, "maxfps"))             nextProf = 0u;
		else if (MatchesTok(sub, "1") || MatchesTok(sub, "bal") || MatchesTok(sub, "balanced"))      nextProf = 1u;
		else if (MatchesTok(sub, "2") || MatchesTok(sub, "hq") || MatchesTok(sub, "quality"))        nextProf = 2u;
		if (nextProf > 2u) {
			SendSampChatInfo("{FF6EC7}<ModernCore> {FFFFFF}Usage: {CCCCCC}/mc profile <0|fps | 1|bal | 2|hq>");
			return;
		}
		ApplyPresetProfile(nextProf);
		_snprintf_s(msg, sizeof(msg), _TRUNCATE, "{FF6EC7}<ModernCore> {FFFFFF}Profile applied: {A8FFB0}%s", profName(g_cfg.activeProfile));
		SendSampChatInfo(msg);
		LogInfo("Overlay: user applied Profile=%u via /mc profile", g_cfg.activeProfile);
		return;
	}
	if (const char *sub = AfterCmd(arg, "af")) {
		char msg[192]{};
		if (*sub == '\0') {
			if (g_cfg.forceAniso == 0u) _snprintf_s(msg, sizeof(msg), _TRUNCATE, "{FF6EC7}<ModernCore> {FFFFFF}Anisotropic Filtering: {A8FFB0}Auto (0) {CCCCCC}(/mc af <0|auto|4|8|16>)");
			else                        _snprintf_s(msg, sizeof(msg), _TRUNCATE, "{FF6EC7}<ModernCore> {FFFFFF}Anisotropic Filtering: {A8FFB0}%ux {CCCCCC}(/mc af <0|auto|4|8|16>)", g_cfg.forceAniso);
			SendSampChatInfo(msg);
			return;
		}
		uint32_t nextAf = 99u;
		if (MatchesTok(sub, "0") || MatchesTok(sub, "auto") || MatchesTok(sub, "off")) nextAf = 0u;
		else if (MatchesTok(sub, "4") || MatchesTok(sub, "4x"))                        nextAf = 4u;
		else if (MatchesTok(sub, "8") || MatchesTok(sub, "8x"))                        nextAf = 8u;
		else if (MatchesTok(sub, "16") || MatchesTok(sub, "16x"))                      nextAf = 16u;
		if (nextAf == 99u) {
			SendSampChatInfo("{FF6EC7}<ModernCore> {FFFFFF}Usage: {CCCCCC}/mc af <0|auto | 4 | 8 | 16>");
			return;
		}
		g_cfg.forceAniso = nextAf;
		SaveConfig();
		if (g_cfg.forceAniso == 0u) _snprintf_s(msg, sizeof(msg), _TRUNCATE, "{FF6EC7}<ModernCore> {FFFFFF}Anisotropic Filtering: {A8FFB0}Auto (0)");
		else                        _snprintf_s(msg, sizeof(msg), _TRUNCATE, "{FF6EC7}<ModernCore> {FFFFFF}Anisotropic Filtering: {A8FFB0}%ux", g_cfg.forceAniso);
		SendSampChatInfo(msg);
		LogInfo("Overlay: user set ForceAniso=%u via /mc af", g_cfg.forceAniso);
		return;
	}
	if (const char *sub = AfterCmd(arg, "msaa")) {
		auto msaaName = [](uint32_t v) -> const char * {
			if (v == 0u) return "Auto (0)";
			if (v == 1u) return "OFF (1)";
			if (v == 2u) return "2x";
			if (v == 4u) return "4x";
			return "8x";
		};
		char msg[192]{};
		if (*sub == '\0') {
			_snprintf_s(msg, sizeof(msg), _TRUNCATE, "{FF6EC7}<ModernCore> {FFFFFF}Force MSAA: {A8FFB0}%s {CCCCCC}(/mc msaa <0|auto|1|off|2|4|8>)", msaaName(g_cfg.forceMsaa));
			SendSampChatInfo(msg);
			return;
		}
		uint32_t nextMsaa = 99u;
		if (MatchesTok(sub, "0") || MatchesTok(sub, "auto"))      nextMsaa = 0u;
		else if (MatchesTok(sub, "1") || MatchesTok(sub, "off"))  nextMsaa = 1u;
		else if (MatchesTok(sub, "2") || MatchesTok(sub, "2x"))   nextMsaa = 2u;
		else if (MatchesTok(sub, "4") || MatchesTok(sub, "4x"))   nextMsaa = 4u;
		else if (MatchesTok(sub, "8") || MatchesTok(sub, "8x"))   nextMsaa = 8u;
		if (nextMsaa == 99u) {
			SendSampChatInfo("{FF6EC7}<ModernCore> {FFFFFF}Usage: {CCCCCC}/mc msaa <0|auto | 1|off | 2 | 4 | 8>");
			return;
		}
		g_cfg.forceMsaa = nextMsaa;
		SaveConfig();
		_snprintf_s(msg, sizeof(msg), _TRUNCATE, "{FF6EC7}<ModernCore> {FFFFFF}Force MSAA: {A8FFB0}%s", msaaName(g_cfg.forceMsaa));
		SendSampChatInfo(msg);
		LogInfo("Overlay: user set ForceMsaa=%u via /mc msaa", g_cfg.forceMsaa);
		return;
	}
	if (const char *sub = AfterCmd(arg, "cas")) {
		char msg[192]{};
		if (*sub == '\0') {
			if (g_cfg.casStrength == 0u) _snprintf_s(msg, sizeof(msg), _TRUNCATE, "{FF6EC7}<ModernCore> {FFFFFF}CAS Sharpening: {A8FFB0}OFF (0%%) {CCCCCC}(/mc cas <0-100>)");
			else                         _snprintf_s(msg, sizeof(msg), _TRUNCATE, "{FF6EC7}<ModernCore> {FFFFFF}CAS Sharpening: {A8FFB0}%u%% {CCCCCC}(/mc cas <0-100>)", g_cfg.casStrength);
			SendSampChatInfo(msg);
			return;
		}
		unsigned long val = 999ul;
		if (MatchesTok(sub, "off")) {
			val = 0ul;
		} else if (*sub >= '0' && *sub <= '9') {
			char *end = nullptr;
			const unsigned long parsed = strtoul(sub, &end, 10);
			if (end != sub && (*end == '\0' || *end == ' ' || *end == '\t'))
				val = parsed;
		}
		if (val > 100ul) {
			SendSampChatInfo("{FF6EC7}<ModernCore> {FFFFFF}Usage: {CCCCCC}/mc cas <0-100>");
			return;
		}
		g_cfg.casStrength = static_cast<uint32_t>(val);
		SaveConfig();
		if (g_cfg.casStrength == 0u) _snprintf_s(msg, sizeof(msg), _TRUNCATE, "{FF6EC7}<ModernCore> {FFFFFF}CAS Sharpening: {A8FFB0}OFF (0%%)");
		else                         _snprintf_s(msg, sizeof(msg), _TRUNCATE, "{FF6EC7}<ModernCore> {FFFFFF}CAS Sharpening: {A8FFB0}%u%%", g_cfg.casStrength);
		SendSampChatInfo(msg);
		LogInfo("Overlay: user set CasStrength=%u via /mc cas", g_cfg.casStrength);
		return;
	}
	if (const char *sub = AfterCmd(arg, "vib")) {
		char msg[192]{};
		if (*sub == '\0') {
			_snprintf_s(msg, sizeof(msg), _TRUNCATE, "{FF6EC7}<ModernCore> {FFFFFF}Color Vibrance: {A8FFB0}%+d {CCCCCC}(/mc vib <-50..100>)", g_cfg.colorVibrance);
			SendSampChatInfo(msg);
			return;
		}
		char *end = nullptr;
		const long val = strtol(sub, &end, 10);
		if (end == sub || (*end != '\0' && *end != ' ' && *end != '\t') || val < -50L || val > 100L) {
			SendSampChatInfo("{FF6EC7}<ModernCore> {FFFFFF}Usage: {CCCCCC}/mc vib <-50..100>");
			return;
		}
		g_cfg.colorVibrance = static_cast<int32_t>(val);
		SaveConfig();
		_snprintf_s(msg, sizeof(msg), _TRUNCATE, "{FF6EC7}<ModernCore> {FFFFFF}Color Vibrance: {A8FFB0}%+d", g_cfg.colorVibrance);
		SendSampChatInfo(msg);
		LogInfo("Overlay: user set ColorVibrance=%d via /mc vib", g_cfg.colorVibrance);
		return;
	}
	if (const char *sub = AfterCmd(arg, "bgfps")) {
		char msg[192]{};
		if (*sub == '\0') {
			if (g_cfg.backgroundFps == 0u) _snprintf_s(msg, sizeof(msg), _TRUNCATE, "{FF6EC7}<ModernCore> {FFFFFF}Background FPS cap: {A8FFB0}OFF (0) {CCCCCC}(/mc bgfps <0|10-60>)");
			else                           _snprintf_s(msg, sizeof(msg), _TRUNCATE, "{FF6EC7}<ModernCore> {FFFFFF}Background FPS cap: {A8FFB0}%u FPS {CCCCCC}(/mc bgfps <0|10-60>)", g_cfg.backgroundFps);
			SendSampChatInfo(msg);
			return;
		}
		unsigned long val = 999ul;
		if (MatchesTok(sub, "off")) {
			val = 0ul;
		} else if (*sub >= '0' && *sub <= '9') {
			char *end = nullptr;
			const unsigned long parsed = strtoul(sub, &end, 10);
			if (end != sub && (*end == '\0' || *end == ' ' || *end == '\t'))
				val = parsed;
		}
		if (val != 0ul && (val < 10ul || val > 60ul)) {
			SendSampChatInfo("{FF6EC7}<ModernCore> {FFFFFF}Usage: {CCCCCC}/mc bgfps <0 (off) | 10-60>");
			return;
		}
		g_cfg.backgroundFps = static_cast<uint32_t>(val);
		SaveConfig();
		if (g_cfg.backgroundFps == 0u) _snprintf_s(msg, sizeof(msg), _TRUNCATE, "{FF6EC7}<ModernCore> {FFFFFF}Background FPS cap: {A8FFB0}OFF (0)");
		else                           _snprintf_s(msg, sizeof(msg), _TRUNCATE, "{FF6EC7}<ModernCore> {FFFFFF}Background FPS cap: {A8FFB0}%u FPS", g_cfg.backgroundFps);
		SendSampChatInfo(msg);
		LogInfo("Overlay: user set BackgroundFps=%u via /mc bgfps", g_cfg.backgroundFps);
		return;
	}
	if (const char *sub = AfterCmd(arg, "crowd")) {
		if (MatchesTok(sub, "0") || MatchesTok(sub, "off"))     g_cfg.adaptiveCrowd = false;
		else if (MatchesTok(sub, "1") || MatchesTok(sub, "on")) g_cfg.adaptiveCrowd = true;
		else                                                    g_cfg.adaptiveCrowd = !g_cfg.adaptiveCrowd;
		SaveConfig();
		char msg[180]{};
		_snprintf_s(msg, sizeof(msg), _TRUNCATE, "{FF6EC7}<ModernCore> {FFFFFF}Adaptive Crowd Throttle: {A8FFB0}%s {CCCCCC}(/mc crowd)", g_cfg.adaptiveCrowd ? "ON" : "OFF");
		SendSampChatInfo(msg);
		LogInfo("Overlay: user set AdaptiveCrowd=%d via /mc crowd", g_cfg.adaptiveCrowd ? 1 : 0);
		return;
	}
	if (const char *sub = AfterCmd(arg, "hudpos")) {
		auto posName = [](uint32_t p) -> const char * {
			if (p == 1u) return "Bottom-Right (br / 1)";
			if (p == 2u) return "Top-Left (tl / 2)";
			if (p == 3u) return "Top-Right (tr / 3)";
			return "Bottom-Center (bc / 0)";
		};
		char msg[192]{};
		if (*sub == '\0') {
			_snprintf_s(msg, sizeof(msg), _TRUNCATE, "{FF6EC7}<ModernCore> {FFFFFF}HUD Position: {A8FFB0}%s {CCCCCC}(/mc hudpos <bc|br|tl|tr>)", posName(g_cfg.hudPosition));
			SendSampChatInfo(msg);
			return;
		}
		uint32_t nextPos = 99u;
		if (MatchesTok(sub, "0") || MatchesTok(sub, "bc"))      nextPos = 0u;
		else if (MatchesTok(sub, "1") || MatchesTok(sub, "br")) nextPos = 1u;
		else if (MatchesTok(sub, "2") || MatchesTok(sub, "tl")) nextPos = 2u;
		else if (MatchesTok(sub, "3") || MatchesTok(sub, "tr")) nextPos = 3u;
		if (nextPos > 3u) {
			SendSampChatInfo("{FF6EC7}<ModernCore> {FFFFFF}Usage: {CCCCCC}/mc hudpos <0|bc | 1|br | 2|tl | 3|tr>");
			return;
		}
		g_cfg.hudPosition = nextPos;
		SaveConfig();
		_snprintf_s(msg, sizeof(msg), _TRUNCATE, "{FF6EC7}<ModernCore> {FFFFFF}HUD Position: {A8FFB0}%s", posName(g_cfg.hudPosition));
		SendSampChatInfo(msg);
		LogInfo("Overlay: user set HudPosition=%u via /mc hudpos", g_cfg.hudPosition);
		return;
	}
	if (_stricmp(arg, "hud") == 0) {
		g_cfg.hudEnabled = !g_cfg.hudEnabled;
		UiSetHudVisible(g_cfg.hudEnabled);
		SaveConfig();
		char msg[160]{};
		_snprintf_s(msg, sizeof(msg), _TRUNCATE, "{FF6EC7}<ModernCore> {FFFFFF}Telemetry HUD: {A8FFB0}%s {CCCCCC}(%s)", g_cfg.hudEnabled ? "ON" : "OFF", g_cfg.hudToggleKeyName);
		SendSampChatInfo(msg);
		return;
	}
	if (_stricmp(arg, "reset") == 0) {
		ResetConfigDefaults();
		UiSetHudVisible(g_cfg.hudEnabled);
		SendSampChatInfo("{FF6EC7}<ModernCore> {FFFFFF}Settings reset to defaults.");
		return;
	}
	if ((_strnicmp(arg, "debug", 5) == 0 && (arg[5] == '\0' || arg[5] == ' ' || arg[5] == '\t')) ||
	    (_strnicmp(arg, "report", 6) == 0 && (arg[6] == '\0' || arg[6] == ' ' || arg[6] == '\t')) ||
	    (_strnicmp(arg, "dump", 4) == 0 && (arg[4] == '\0' || arg[4] == ' ' || arg[4] == '\t'))) {
		const char *sub = (_strnicmp(arg, "report", 6) == 0) ? (arg + 6) : ((_strnicmp(arg, "dump", 4) == 0) ? (arg + 4) : (arg + 5));
		while (*sub == ' ' || *sub == '\t') ++sub;
		if (_stricmp(sub, "stop") == 0) {
			DebugSessionStopNow();
			return;
		}
		uint32_t sec = 15u;
		const char *note = sub;
		if (*sub != '\0') {
			char *end = nullptr;
			const unsigned long val = strtoul(sub, &end, 10);
			if (end != sub && (*end == '\0' || *end == ' ' || *end == '\t') && val >= 3ul && val <= 120ul) {
				sec = static_cast<uint32_t>(val);
				note = end;
				while (*note == ' ' || *note == '\t') ++note;
			}
		}
		DebugSessionStart(sec, note);
		return;
	}
	if (_strnicmp(arg, "tick", 4) == 0 && (arg[4] == ' ' || arg[4] == '\t' || arg[4] == '\0')) {
		const char *sub = arg + 4;
		while (*sub == ' ' || *sub == '\t') ++sub;
		char msg[192]{};
		if (*sub == '\0') {
			if (g_cfg.simHz == 0u) _snprintf_s(msg, sizeof(msg), _TRUNCATE, "{FF6EC7}<ModernCore> {FFFFFF}Sim tick: {A8FFB0}Uncapped (0) {CCCCCC}(/mc tick <0 | 20-1000>)");
			else                   _snprintf_s(msg, sizeof(msg), _TRUNCATE, "{FF6EC7}<ModernCore> {FFFFFF}Sim tick: {A8FFB0}%u Hz {CCCCCC}(/mc tick <0 | 20-1000>)", g_cfg.simHz);
			SendSampChatInfo(msg);
			return;
		}
		char *end = nullptr;
		const unsigned long val = strtoul(sub, &end, 10);
		if (end == sub || (*end != '\0' && *end != ' ' && *end != '\t') || (val != 0ul && (val < 20ul || val > 1000ul))) {
			SendSampChatInfo("{FF6EC7}<ModernCore> {FFFFFF}Usage: {CCCCCC}/mc tick <0 (uncapped) | 20-1000>");
			return;
		}
		g_cfg.simHz = static_cast<uint32_t>(val);
		SaveConfig();
		if (g_cfg.simHz == 0u) _snprintf_s(msg, sizeof(msg), _TRUNCATE, "{FF6EC7}<ModernCore> {FFFFFF}Sim tick: {A8FFB0}Uncapped (0)");
		else _snprintf_s(msg, sizeof(msg), _TRUNCATE, g_cfg.simHz < 60u ? "{FF6EC7}<ModernCore> {FFFFFF}Sim tick: {FFCC66}%u Hz {CCCCCC}(<60 Hz slows enemy anims; 60-100 Hz for PvP)" : "{FF6EC7}<ModernCore> {FFFFFF}Sim tick: {A8FFB0}%u Hz", g_cfg.simHz);
		SendSampChatInfo(msg);
		LogInfo("Overlay: user set SimHz=%u via /mc tick", g_cfg.simHz);
		return;
	}
	const bool isPedTickCmd = (_strnicmp(arg, "pedtick", 7) == 0 && (arg[7] == ' ' || arg[7] == '\t' || arg[7] == '\0'));
	const bool isCbugAlias  = (_strnicmp(arg, "cbug", 4) == 0 && (arg[4] == ' ' || arg[4] == '\t' || arg[4] == '\0'));
	if (isPedTickCmd || isCbugAlias) {
		const char *sub = arg + (isPedTickCmd ? 7 : 4);
		while (*sub == ' ' || *sub == '\t') ++sub;
		char msg[224]{};
		if (*sub == '\0') {
			if (g_cfg.pedTickHz == 0u) _snprintf_s(msg, sizeof(msg), _TRUNCATE, "{FF6EC7}<ModernCore> {FFFFFF}Ped tick: {A8FFB0}OFF (0) {CCCCCC}(/mc pedtick <0 | 20-1000>)");
			else                       _snprintf_s(msg, sizeof(msg), _TRUNCATE, "{FF6EC7}<ModernCore> {FFFFFF}Ped tick: {A8FFB0}%u Hz {CCCCCC}(Sim: %u Hz | /mc pedtick <0 | 20-1000>)", g_cfg.pedTickHz, g_cfg.simHz);
			SendSampChatInfo(msg);
			return;
		}
		char *end = nullptr;
		const unsigned long val = strtoul(sub, &end, 10);
		if (end == sub || (*end != '\0' && *end != ' ' && *end != '\t') || (val != 0ul && (val < 20ul || val > 1000ul))) {
			SendSampChatInfo("{FF6EC7}<ModernCore> {FFFFFF}Usage: {CCCCCC}/mc pedtick <0 (off) | 20-1000>");
			return;
		}
		g_cfg.pedTickHz = static_cast<uint32_t>(val);
		SaveConfig();
		if (g_cfg.pedTickHz == 0u) _snprintf_s(msg, sizeof(msg), _TRUNCATE, "{FF6EC7}<ModernCore> {FFFFFF}Ped tick: {A8FFB0}OFF (0) {CCCCCC}(local player uses world SimHz)");
		else                       _snprintf_s(msg, sizeof(msg), _TRUNCATE, "{FF6EC7}<ModernCore> {FFFFFF}Ped tick: {A8FFB0}%u Hz {CCCCCC}(local ped, +C & car physics)", g_cfg.pedTickHz);
		SendSampChatInfo(msg);
		LogInfo("Overlay: user set PedTick=%u via /mc %s (SimHz=%u)", g_cfg.pedTickHz, isPedTickCmd ? "pedtick" : "cbug", g_cfg.simHz);
		return;
	}
	if (_strnicmp(arg, "fps", 3) == 0 && (arg[3] == ' ' || arg[3] == '\t' || arg[3] == '\0')) {
		const char *sub = arg + 3;
		while (*sub == ' ' || *sub == '\t') ++sub;
		char msg[192]{};
		if (*sub == '\0') {
			const uint32_t cur = GetMaxFps();
			if (cur == 0u) _snprintf_s(msg, sizeof(msg), _TRUNCATE, "{FF6EC7}<ModernCore> {FFFFFF}FPS limit: {A8FFB0}Unlimited (0) {CCCCCC}(/mc fps <0 | 10-10000>)");
			else           _snprintf_s(msg, sizeof(msg), _TRUNCATE, "{FF6EC7}<ModernCore> {FFFFFF}FPS limit: {A8FFB0}%u {CCCCCC}(/mc fps <0 | 10-10000>)", cur);
			SendSampChatInfo(msg);
			return;
		}
		char *end = nullptr;
		const unsigned long val = strtoul(sub, &end, 10);
		if (end == sub || (*end != '\0' && *end != ' ' && *end != '\t') || (val != 0ul && (val < 10ul || val > 10000ul))) {
			SendSampChatInfo("{FF6EC7}<ModernCore> {FFFFFF}Usage: {CCCCCC}/mc fps <0 (unlimited) | 10-10000>");
			return;
		}
		SetMaxFps(static_cast<uint32_t>(val), true);
		if (val == 0ul) _snprintf_s(msg, sizeof(msg), _TRUNCATE, "{FF6EC7}<ModernCore> {FFFFFF}FPS limit: {A8FFB0}Unlimited {CCCCCC}(Sim: %u Hz)", g_cfg.simHz);
		else            _snprintf_s(msg, sizeof(msg), _TRUNCATE, "{FF6EC7}<ModernCore> {FFFFFF}FPS limit: {A8FFB0}%lu {CCCCCC}(Sim: %u Hz)", val, g_cfg.simHz);
		SendSampChatInfo(msg);
		LogInfo("Overlay: user set MaxFps=%lu via /mc fps (SimHz=%u)", val, g_cfg.simHz);
		return;
	}
	if (_strnicmp(arg, "ab", 2) == 0 && (arg[2] == ' ' || arg[2] == '\t' || arg[2] == '\0')) {
		const char *sub = arg + 2;
		while (*sub == ' ' || *sub == '\t') ++sub;
		char msg[160]{};
		if (_stricmp(sub, "font") == 0) {
			g_cfg.fontAtlas = !g_cfg.fontAtlas;
			_snprintf_s(msg, sizeof(msg), _TRUNCATE, "-> MC A/B fontAtlas = %s (live)", g_cfg.fontAtlas ? "ON" : "OFF");
		} else if (_stricmp(sub, "replay") == 0) {
			g_cfg.decoupledTick = !g_cfg.decoupledTick;
			_snprintf_s(msg, sizeof(msg), _TRUNCATE, "-> MC A/B decoupledReplay = %s (live)", g_cfg.decoupledTick ? "ON" : "OFF");
		} else if (_stricmp(sub, "cam") == 0) {
			g_cfg.cameraInterp = !g_cfg.cameraInterp;
			_snprintf_s(msg, sizeof(msg), _TRUNCATE, "-> MC A/B cameraInterp = %s (live)", g_cfg.cameraInterp ? "ON" : "OFF");
		} else if (_stricmp(sub, "ret") == 0) {
			const bool next = !(g_cfg.retainedStatic || g_cfg.retainedDynamic || g_cfg.retainedIm3D);
			g_cfg.retainedStatic = g_cfg.retainedDynamic = g_cfg.retainedIm3D = next;
			_snprintf_s(msg, sizeof(msg), _TRUNCATE, "-> MC A/B retained(Static/Dyn/Im3D) = %s (live)", next ? "ON" : "OFF");
		} else if (_stricmp(sub, "hiz") == 0) {
			g_cfg.hiZCulling = !g_cfg.hiZCulling;
			_snprintf_s(msg, sizeof(msg), _TRUNCATE, "-> MC A/B hiZCulling = %s (live)", g_cfg.hiZCulling ? "ON" : "OFF");
		} else if (_stricmp(sub, "wt") == 0) {
			g_cfg.worldTextGpu = !g_cfg.worldTextGpu;
			_snprintf_s(msg, sizeof(msg), _TRUNCATE, "-> MC A/B worldTextGpu = %s (live)", g_cfg.worldTextGpu ? "ON" : "OFF");
		} else {
			_snprintf_s(msg, sizeof(msg), _TRUNCATE,
			            "-> MC A/B: font=%d replay=%d cam=%d ret=%d hiz=%d wt=%d | /mc ab <font|replay|cam|ret|hiz|wt>",
			            g_cfg.fontAtlas ? 1 : 0, g_cfg.decoupledTick ? 1 : 0, g_cfg.cameraInterp ? 1 : 0,
			            g_cfg.retainedStatic ? 1 : 0, g_cfg.hiZCulling ? 1 : 0, g_cfg.worldTextGpu ? 1 : 0);
		}
		SendSampChatInfo(msg);
		LogInfo("%s", msg);
		return;
	}
	if (_strnicmp(arg, "lang", 4) == 0 && (arg[4] == ' ' || arg[4] == '\t' || arg[4] == '\0')) {
		const char *sub = arg + 4;
		while (*sub == ' ' || *sub == '\t') ++sub;
		if (_stricmp(sub, "en") == 0 || _stricmp(sub, "english") == 0) g_cfg.language = 1u;
		else if (_stricmp(sub, "ru") == 0 || _stricmp(sub, "russian") == 0) g_cfg.language = 0u;
		else if (_stricmp(sub, "zh") == 0 || _stricmp(sub, "cn") == 0 || _stricmp(sub, "chinese") == 0) g_cfg.language = 2u;
		else g_cfg.language = static_cast<uint8_t>((g_cfg.language + 1u) % 3u);
		g_cfg.english = (g_cfg.language == 1u);
		SaveConfig();
		SendSampChatInfo(g_cfg.language == 2u
			? "{FF6EC7}<ModernCore> {FFFFFF}Language: {A8FFB0}Chinese (ZH) {CCCCCC}(ModernCore.ini updated)"
			: (g_cfg.language == 1u
				? "{FF6EC7}<ModernCore> {FFFFFF}Language: {A8FFB0}English {CCCCCC}(ModernCore.ini updated)"
				: "{FF6EC7}<ModernCore> {FFFFFF}Язык: {A8FFB0}Русский {CCCCCC}(ModernCore.ini обновлён)"));
		return;
	}
	SendMcCommandList();
}

} // namespace

bool TryRegisterMcCommand()
{
	return RegisterSampCommand("mc", &hkCmdMc);
}

} // namespace mc::ui
