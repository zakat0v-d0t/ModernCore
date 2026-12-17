#pragma once

#include <stddef.h>
#include <stdint.h>
#include <windows.h>

namespace mc::ui {

void InitOverlayController();
void SetOverlayCursorContext(HWND hwnd, bool (*extD3dCursorVisFn)());
void TickOverlayController();
void ShutdownOverlayController();

// Returns true if the message was consumed by the ModernCore overlay / settings drawer.
bool HandleOverlayWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

// Extended 3-line diagnostic HUD toggle (for /mc debug overlay inspection).
bool UiIsDebugHud();
void UiSetDebugHud(bool on);

// Internal hooks between overlay_controller.cpp and overlay_commands.cpp.
bool TryRegisterMcCommand();
void ToggleOverlayMenu();

} // namespace mc::ui
