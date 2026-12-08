// Copyright (C) 2009-present, Panagiotis Christopoulos Charitos and contributors.
// All rights reserved.
// Code licensed under the BSD License.
// http://www.anki3d.org/LICENSE

#include <AnKi/Ui/UiCanvas.h>
#include <AnKi/Ui/UiManager.h>
#include <AnKi/Resource/ResourceManager.h>
#include <AnKi/GpuMemory/RebarTransientMemoryPool.h>
#include <AnKi/Window/Input.h>
#include <AnKi/Window/NativeWindow.h>
#include <AnKi/Gr/Sampler.h>
#include <AnKi/Gr/GrManager.h>
#include <AnKi/Gr/CommandBuffer.h>
#include <AnKi/Resource/GenericResource.h>

namespace anki {

[[maybe_unused]] static void setColorStyleAdia()
{
	ImGuiStyle& style = ImGui::GetStyle();
	ImVec4* colors = style.Colors;

	// Base Colors
	const Vec4 bgColor = Vec4(0.10f, 0.105f, 0.11f, 1.00f);
	const Vec4 lightBgColor = Vec4(0.15f, 0.16f, 0.17f, 1.00f);
	const Vec4 panelColor = Vec4(0.17f, 0.18f, 0.19f, 1.00f);
	const Vec4 panelHoverColor = Vec4(0.20f, 0.22f, 0.24f, 1.00f);
	const Vec4 panelActiveColor = Vec4(0.23f, 0.26f, 0.29f, 1.00f);
	const Vec4 textColor = Vec4(0.86f, 0.87f, 0.88f, 1.00f);
	const Vec4 textDisabledColor = Vec4(0.50f, 0.50f, 0.50f, 1.00f);
	const Vec4 borderColor = Vec4(0.14f, 0.16f, 0.18f, 1.00f);
	const Vec4 blueColor = Vec4(0.26f, 0.59f, 0.98f, 1.00f);

	// Main menu
	colors[ImGuiCol_MenuBarBg] = bgColor;

	// Text
	colors[ImGuiCol_Text] = textColor;
	colors[ImGuiCol_TextDisabled] = textDisabledColor;

	// Windows
	colors[ImGuiCol_WindowBg] = bgColor;
	colors[ImGuiCol_ChildBg] = bgColor;
	colors[ImGuiCol_PopupBg] = bgColor;
	colors[ImGuiCol_Border] = borderColor;
	colors[ImGuiCol_BorderShadow] = borderColor;

	// Headers
	colors[ImGuiCol_Header] = blueColor;
	colors[ImGuiCol_HeaderHovered] = blueColor;
	colors[ImGuiCol_HeaderActive] = blueColor;

	// Buttons
	colors[ImGuiCol_Button] = panelColor;
	colors[ImGuiCol_ButtonHovered] = panelHoverColor;
	colors[ImGuiCol_ButtonActive] = panelActiveColor;

	// Frame BG
	colors[ImGuiCol_FrameBg] = lightBgColor;
	colors[ImGuiCol_FrameBgHovered] = panelHoverColor;
	colors[ImGuiCol_FrameBgActive] = panelActiveColor;

	// Tabs
	colors[ImGuiCol_Tab] = panelColor;
	colors[ImGuiCol_TabHovered] = panelHoverColor;
	colors[ImGuiCol_TabSelected] = panelActiveColor;
	colors[ImGuiCol_TabDimmed] = panelColor;
	colors[ImGuiCol_TabDimmedSelected] = panelHoverColor;

	// Title
	colors[ImGuiCol_TitleBg] = bgColor;
	colors[ImGuiCol_TitleBgActive] = bgColor;
	colors[ImGuiCol_TitleBgCollapsed] = bgColor;

	// Scrollbar
	colors[ImGuiCol_ScrollbarBg] = bgColor;
	colors[ImGuiCol_ScrollbarGrab] = panelColor;
	colors[ImGuiCol_ScrollbarGrabHovered] = panelHoverColor;
	colors[ImGuiCol_ScrollbarGrabActive] = panelActiveColor;

	// Checkmark
	colors[ImGuiCol_CheckMark] = blueColor;

	// Slider
	colors[ImGuiCol_SliderGrab] = blueColor;
	colors[ImGuiCol_SliderGrabActive] = blueColor;

	// Resize Grip
	colors[ImGuiCol_ResizeGrip] = panelColor;
	colors[ImGuiCol_ResizeGripHovered] = panelHoverColor;
	colors[ImGuiCol_ResizeGripActive] = panelActiveColor;

	// Separator
	colors[ImGuiCol_Separator] = borderColor;
	colors[ImGuiCol_SeparatorHovered] = panelHoverColor;
	colors[ImGuiCol_SeparatorActive] = panelActiveColor;

	// Plot
	colors[ImGuiCol_PlotLines] = textColor;
	colors[ImGuiCol_PlotLinesHovered] = panelActiveColor;
	colors[ImGuiCol_PlotHistogram] = textColor;
	colors[ImGuiCol_PlotHistogramHovered] = panelActiveColor;

	// Text Selected BG
	colors[ImGuiCol_TextSelectedBg] = blueColor;

	// Modal Window Dim Bg
	colors[ImGuiCol_ModalWindowDimBg] = Vec4(0.10f, 0.105f, 0.11f, 0.5f);

	// Tables
	colors[ImGuiCol_TableHeaderBg] = panelColor;
	colors[ImGuiCol_TableBorderStrong] = borderColor;
	colors[ImGuiCol_TableBorderLight] = borderColor;
	colors[ImGuiCol_TableRowBg] = bgColor;
	colors[ImGuiCol_TableRowBgAlt] = lightBgColor;

	// Styles
	style.FrameBorderSize = 1.0f;
	style.FrameRounding = 2.0f;
	style.WindowBorderSize = 1.0f;
	style.PopupBorderSize = 1.0f;
	style.ScrollbarSize = 12.0f;
	style.ScrollbarRounding = 2.0f;
	style.GrabMinSize = 7.0f;
	style.GrabRounding = 2.0f;
	style.TabBorderSize = 1.0f;
	style.TabRounding = 2.0f;

	// Reduced Padding and Spacing
	style.WindowPadding = Vec2(5.0f, 5.0f);
	style.FramePadding = Vec2(4.0f, 3.0f);
	style.ItemSpacing = Vec2(6.0f, 4.0f);
	style.ItemInnerSpacing = Vec2(4.0f, 4.0f);
}

[[maybe_unused]] static void setStypeHalfLife()
{
	ImVec4* colors = ImGui::GetStyle().Colors;
	colors[ImGuiCol_Text] = ImVec4(1.00f, 1.00f, 1.00f, 1.00f);
	colors[ImGuiCol_TextDisabled] = ImVec4(0.50f, 0.50f, 0.50f, 1.00f);
	colors[ImGuiCol_WindowBg] = ImVec4(0.29f, 0.34f, 0.26f, 1.00f);
	colors[ImGuiCol_ChildBg] = ImVec4(0.29f, 0.34f, 0.26f, 1.00f);
	colors[ImGuiCol_PopupBg] = ImVec4(0.24f, 0.27f, 0.20f, 1.00f);
	colors[ImGuiCol_Border] = ImVec4(0.54f, 0.57f, 0.51f, 0.50f);
	colors[ImGuiCol_BorderShadow] = ImVec4(0.14f, 0.16f, 0.11f, 0.52f);
	colors[ImGuiCol_FrameBg] = ImVec4(0.24f, 0.27f, 0.20f, 1.00f);
	colors[ImGuiCol_FrameBgHovered] = ImVec4(0.27f, 0.30f, 0.23f, 1.00f);
	colors[ImGuiCol_FrameBgActive] = ImVec4(0.30f, 0.34f, 0.26f, 1.00f);
	colors[ImGuiCol_TitleBg] = ImVec4(0.24f, 0.27f, 0.20f, 1.00f);
	colors[ImGuiCol_TitleBgActive] = ImVec4(0.29f, 0.34f, 0.26f, 1.00f);
	colors[ImGuiCol_TitleBgCollapsed] = ImVec4(0.00f, 0.00f, 0.00f, 0.51f);
	colors[ImGuiCol_MenuBarBg] = ImVec4(0.24f, 0.27f, 0.20f, 1.00f);
	colors[ImGuiCol_ScrollbarBg] = ImVec4(0.35f, 0.42f, 0.31f, 1.00f);
	colors[ImGuiCol_ScrollbarGrab] = ImVec4(0.28f, 0.32f, 0.24f, 1.00f);
	colors[ImGuiCol_ScrollbarGrabHovered] = ImVec4(0.25f, 0.30f, 0.22f, 1.00f);
	colors[ImGuiCol_ScrollbarGrabActive] = ImVec4(0.23f, 0.27f, 0.21f, 1.00f);
	colors[ImGuiCol_CheckMark] = ImVec4(0.59f, 0.54f, 0.18f, 1.00f);
	colors[ImGuiCol_SliderGrab] = ImVec4(0.35f, 0.42f, 0.31f, 1.00f);
	colors[ImGuiCol_SliderGrabActive] = ImVec4(0.54f, 0.57f, 0.51f, 0.50f);
	colors[ImGuiCol_Button] = ImVec4(0.29f, 0.34f, 0.26f, 0.40f);
	colors[ImGuiCol_ButtonHovered] = ImVec4(0.35f, 0.42f, 0.31f, 1.00f);
	colors[ImGuiCol_ButtonActive] = ImVec4(0.54f, 0.57f, 0.51f, 0.50f);
	colors[ImGuiCol_Header] = ImVec4(0.35f, 0.42f, 0.31f, 1.00f);
	colors[ImGuiCol_HeaderHovered] = ImVec4(0.35f, 0.42f, 0.31f, 0.6f);
	colors[ImGuiCol_HeaderActive] = ImVec4(0.54f, 0.57f, 0.51f, 0.50f);
	colors[ImGuiCol_Separator] = ImVec4(0.14f, 0.16f, 0.11f, 1.00f);
	colors[ImGuiCol_SeparatorHovered] = ImVec4(0.54f, 0.57f, 0.51f, 1.00f);
	colors[ImGuiCol_SeparatorActive] = ImVec4(0.59f, 0.54f, 0.18f, 1.00f);
	colors[ImGuiCol_ResizeGrip] = ImVec4(0.19f, 0.23f, 0.18f, 0.00f); // grip invis
	colors[ImGuiCol_ResizeGripHovered] = ImVec4(0.54f, 0.57f, 0.51f, 1.00f);
	colors[ImGuiCol_ResizeGripActive] = ImVec4(0.59f, 0.54f, 0.18f, 1.00f);
	colors[ImGuiCol_Tab] = ImVec4(0.35f, 0.42f, 0.31f, 1.00f);
	colors[ImGuiCol_TabHovered] = ImVec4(0.54f, 0.57f, 0.51f, 0.78f);
	colors[ImGuiCol_TabSelected] = ImVec4(0.59f, 0.54f, 0.18f, 1.00f);
	colors[ImGuiCol_TabDimmed] = ImVec4(0.24f, 0.27f, 0.20f, 1.00f);
	colors[ImGuiCol_TabDimmedSelected] = ImVec4(0.35f, 0.42f, 0.31f, 1.00f);
	colors[ImGuiCol_DockingPreview] = ImVec4(0.59f, 0.54f, 0.18f, 1.00f);
	colors[ImGuiCol_DockingEmptyBg] = ImVec4(0.20f, 0.20f, 0.20f, 1.00f);
	colors[ImGuiCol_PlotLines] = ImVec4(0.61f, 0.61f, 0.61f, 1.00f);
	colors[ImGuiCol_PlotLinesHovered] = ImVec4(0.59f, 0.54f, 0.18f, 1.00f);
	colors[ImGuiCol_PlotHistogram] = ImVec4(1.00f, 0.78f, 0.28f, 1.00f);
	colors[ImGuiCol_PlotHistogramHovered] = ImVec4(1.00f, 0.60f, 0.00f, 1.00f);
	colors[ImGuiCol_TextSelectedBg] = ImVec4(0.59f, 0.54f, 0.18f, 1.00f);
	colors[ImGuiCol_DragDropTarget] = ImVec4(0.73f, 0.67f, 0.24f, 1.00f);
	colors[ImGuiCol_NavCursor] = ImVec4(0.59f, 0.54f, 0.18f, 1.00f);
	colors[ImGuiCol_NavWindowingHighlight] = ImVec4(1.00f, 1.00f, 1.00f, 0.70f);
	colors[ImGuiCol_NavWindowingDimBg] = ImVec4(0.80f, 0.80f, 0.80f, 0.20f);
	colors[ImGuiCol_ModalWindowDimBg] = ImVec4(0.80f, 0.80f, 0.80f, 0.35f);

	ImGuiStyle& style = ImGui::GetStyle();
	style.FrameBorderSize = 1.0f;
	style.WindowRounding = 0.0f;
	style.ChildRounding = 0.0f;
	style.FrameRounding = 0.0f;
	style.PopupRounding = 0.0f;
	style.ScrollbarRounding = 0.0f;
	style.GrabRounding = 0.0f;
	style.TabRounding = 0.0f;
}

[[maybe_unused]] static void setColorStyleSlate()
{
	ImGuiStyle& style = ImGui::GetStyle();

	// Palette
	auto hex = [](U32 rgb, F32 a) {
		return Vec4(F32((rgb >> 16) & 0xFF) / 255.0f, F32((rgb >> 8) & 0xFF) / 255.0f, F32(rgb & 0xFF) / 255.0f, a);
	};
	auto alpha = [](Vec4 c, F32 a) {
		c.w = a;
		return c;
	};
	const Vec4 bgDeep = hex(0x242424, 1.0f); // Docking gaps, empty dock space
	const Vec4 bgBar = hex(0x2A2A2A, 1.0f); // Title bars, tab bars
	const Vec4 bgBarActive = hex(0x343434, 1.0f); // Title bar of the focused window
	const Vec4 bgPopup = hex(0x2B2B2B, 1.0f); // Popups, menus, tooltips
	const Vec4 bgWindow = hex(0x303030, 1.0f); // Window content
	const Vec4 bgMenu = hex(0x333333, 1.0f); // Menu bar
	const Vec4 surface = hex(0x3A3A3A, 1.0f); // Frames (inputs, checkboxes, combos)
	const Vec4 surfaceHovered = hex(0x47423A, 1.0f); // Hovered/edited frames lean towards the interactive gold
	const Vec4 surfaceActive = hex(0x4D473A, 1.0f);
	const Vec4 header = hex(0x404040, 1.0f); // Table headers
	const Vec4 border = hex(0x3C3C3C, 1.0f);
	const Vec4 borderLight = hex(0x363636, 1.0f); // Inner table borders
	const Vec4 borderHighlight = hex(0x626262, 1.0f);
	const Vec4 text = hex(0xE8E8E8, 1.0f);
	const Vec4 textMuted = hex(0x8C8C8C, 1.0f);
	const Vec4 accent = hex(0xD6A94F, 1.0f); // Check marks, text cursor, links, tab overline
	const Vec4 accentDim = hex(0xA78540, 1.0f); // Plots, progress bars (brighten to accent on hover)
	const Vec4 clear = Vec4(0.0f);

	// Interactive: one idle/hovered/active ramp shared by every gold control (buttons, grabs, menu items, selectables, tabs, grips, separators)
	const Vec4 interactive = hex(0x856A33, 1.0f);
	const Vec4 interactiveHovered = hex(0x977839, 1.0f);
	const Vec4 interactiveActive = hex(0xA88540, 1.0f);
	const Vec4 interactiveDim = hex(0x564D3A, 1.0f); // Selection at rest: selected rows, open menus, collapsing headers, unfocused selected tab

	// Sizes
	style.WindowPadding = Vec2(8.0f, 8.0f);
	style.FramePadding = Vec2(8.0f, 3.0f);
	style.CellPadding = Vec2(6.0f, 2.0f);
	style.ItemSpacing = Vec2(8.0f, 4.0f);
	style.ItemInnerSpacing = Vec2(6.0f, 4.0f);
	style.IndentSpacing = 18.0f;
	style.ScrollbarSize = 10.0f;
	style.GrabMinSize = 10.0f;

	style.WindowBorderSize = 1.0f;
	style.ChildBorderSize = 1.0f;
	style.PopupBorderSize = 1.0f;
	style.FrameBorderSize = 0.0f;
	style.TabBorderSize = 0.0f;
	style.TabBarBorderSize = 1.0f;
	style.TabBarOverlineSize = 1.0f;

	style.WindowRounding = 4.0f;
	style.ChildRounding = 4.0f;
	style.FrameRounding = 3.0f;
	style.PopupRounding = 4.0f;
	style.ScrollbarRounding = 3.0f; // Match GrabRounding: scrollbar and slider grabs share colors and shape
	style.GrabRounding = 3.0f;
	style.TabRounding = 3.0f;

	style.WindowTitleAlign = Vec2(0.0f, 0.5f);
	style.WindowMenuButtonPosition = ImGuiDir_Left;
	style.ColorButtonPosition = ImGuiDir_Left;
	style.SeparatorTextBorderSize = 1.0f;
	style.DisabledAlpha = 0.5f;
	style.DockingSeparatorSize = 2.0f;

	// Colors
	ImVec4* colors = style.Colors;
	colors[ImGuiCol_Text] = text;
	colors[ImGuiCol_TextDisabled] = textMuted;
	colors[ImGuiCol_WindowBg] = bgWindow;
	colors[ImGuiCol_ChildBg] = clear;
	colors[ImGuiCol_PopupBg] = bgPopup;
	colors[ImGuiCol_Border] = border;
	colors[ImGuiCol_BorderShadow] = clear;
	colors[ImGuiCol_FrameBg] = surface;
	colors[ImGuiCol_FrameBgHovered] = surfaceHovered;
	colors[ImGuiCol_FrameBgActive] = surfaceActive;
	colors[ImGuiCol_TitleBg] = bgBar;
	colors[ImGuiCol_TitleBgActive] = bgBarActive;
	colors[ImGuiCol_TitleBgCollapsed] = bgBar;
	colors[ImGuiCol_MenuBarBg] = bgMenu;
	colors[ImGuiCol_ScrollbarBg] = clear;
	colors[ImGuiCol_ScrollbarGrab] = interactive;
	colors[ImGuiCol_ScrollbarGrabHovered] = interactiveHovered;
	colors[ImGuiCol_ScrollbarGrabActive] = interactiveActive;
	colors[ImGuiCol_CheckMark] = accent;
	colors[ImGuiCol_SliderGrab] = interactive;
	colors[ImGuiCol_SliderGrabActive] = interactiveActive;
	colors[ImGuiCol_Button] = interactive;
	colors[ImGuiCol_ButtonHovered] = interactiveHovered;
	colors[ImGuiCol_ButtonActive] = interactiveActive;
	colors[ImGuiCol_Header] = interactiveDim;
	colors[ImGuiCol_HeaderHovered] = interactiveHovered;
	colors[ImGuiCol_HeaderActive] = interactiveActive;
	colors[ImGuiCol_Separator] = border;
	colors[ImGuiCol_SeparatorHovered] = interactiveHovered;
	colors[ImGuiCol_SeparatorActive] = interactiveActive;
	colors[ImGuiCol_ResizeGrip] = clear;
	colors[ImGuiCol_ResizeGripHovered] = interactiveHovered;
	colors[ImGuiCol_ResizeGripActive] = interactiveActive;
	colors[ImGuiCol_InputTextCursor] = accent;
	colors[ImGuiCol_Tab] = bgBar;
	colors[ImGuiCol_TabHovered] = interactiveHovered;
	colors[ImGuiCol_TabSelected] = interactive;
	colors[ImGuiCol_TabSelectedOverline] = accent;
	colors[ImGuiCol_TabDimmed] = bgBar;
	colors[ImGuiCol_TabDimmedSelected] = interactiveDim;
	colors[ImGuiCol_TabDimmedSelectedOverline] = clear;
	colors[ImGuiCol_DockingPreview] = alpha(accent, 0.30f);
	colors[ImGuiCol_DockingEmptyBg] = bgDeep;
	colors[ImGuiCol_PlotLines] = accentDim;
	colors[ImGuiCol_PlotLinesHovered] = accent;
	colors[ImGuiCol_PlotHistogram] = accentDim;
	colors[ImGuiCol_PlotHistogramHovered] = accent;
	colors[ImGuiCol_TableHeaderBg] = header;
	colors[ImGuiCol_TableBorderStrong] = border;
	colors[ImGuiCol_TableBorderLight] = borderLight;
	colors[ImGuiCol_TableRowBg] = clear;
	colors[ImGuiCol_TableRowBgAlt] = hex(0xFFFFFF, 0.025f);
	colors[ImGuiCol_TextLink] = accent;
	colors[ImGuiCol_TextSelectedBg] = alpha(accent, 0.30f);
	colors[ImGuiCol_TreeLines] = borderHighlight;
	colors[ImGuiCol_DragDropTarget] = accent;
	colors[ImGuiCol_NavCursor] = accent;
	colors[ImGuiCol_NavWindowingHighlight] = alpha(accent, 0.70f);
	colors[ImGuiCol_NavWindowingDimBg] = hex(0x000000, 0.50f);
	colors[ImGuiCol_ModalWindowDimBg] = hex(0x000000, 0.50f);
}

// Catppuccin Mocha #2: https://github.com/ocornut/imgui/issues/707#issuecomment-3592676777 (brenocq, 2025)
// - Palette: official Catppuccin Mocha (https://github.com/catppuccin/palette)
// - Single accent: Sapphire. Links use Blue (Catppuccin style guide).
// - Greys follow one ladder everywhere: normal surface0 -> hovered surface1 -> active/selected surface2.
// - Requires Dear ImGui 1.92.9+ for MenuItemRounding/SelectableRounding (1.92.8+ for CheckboxSelectedBg); those lines are skipped on older versions.
// - Sets every ImGuiCol_ explicitly, so it does not depend on StyleColorsDark().
// -----------------------------------------------------------------------------
[[maybe_unused]] static void setCatppuccinMochaStyle()
{
	ImGuiStyle& style = ImGui::GetStyle();
	ImVec4* colors = style.Colors;

	// Palette (official Catppuccin Mocha)
	const ImVec4 mantle = ImVec4(0.094f, 0.094f, 0.145f, 1.0f); // #181825
	const ImVec4 base = ImVec4(0.118f, 0.118f, 0.180f, 1.0f); // #1e1e2e
	const ImVec4 surface0 = ImVec4(0.192f, 0.196f, 0.267f, 1.0f); // #313244
	const ImVec4 surface1 = ImVec4(0.271f, 0.278f, 0.353f, 1.0f); // #45475a
	const ImVec4 surface2 = ImVec4(0.345f, 0.357f, 0.439f, 1.0f); // #585b70
	const ImVec4 overlay0 = ImVec4(0.424f, 0.439f, 0.525f, 1.0f); // #6c7086
	const ImVec4 overlay2 = ImVec4(0.576f, 0.600f, 0.698f, 1.0f); // #9399b2
	const ImVec4 subtext0 = ImVec4(0.651f, 0.678f, 0.784f, 1.0f); // #a6adc8
	const ImVec4 text = ImVec4(0.804f, 0.839f, 0.957f, 1.0f); // #cdd6f4
	const ImVec4 sapphire = ImVec4(0.455f, 0.780f, 0.925f, 1.0f); // #74c7ec  (the accent)
	const ImVec4 blue = ImVec4(0.537f, 0.706f, 0.980f, 1.0f); // #89b4fa  (links)
	const ImVec4 clear = ImVec4(0.0f, 0.0f, 0.0f, 0.0f);
	const ImVec4 dim = ImVec4(0.0f, 0.0f, 0.0f, 0.35f);

	// Text
	colors[ImGuiCol_Text] = text;
	colors[ImGuiCol_TextDisabled] = subtext0;
	colors[ImGuiCol_TextLink] = blue;
	colors[ImGuiCol_TextSelectedBg] = surface2;
	colors[ImGuiCol_InputTextCursor] = sapphire;

	// Backgrounds
	colors[ImGuiCol_WindowBg] = base;
	colors[ImGuiCol_ChildBg] = base;
	colors[ImGuiCol_PopupBg] = mantle; // darker than inputs/selected rows so they show inside popups
	colors[ImGuiCol_MenuBarBg] = mantle;
	colors[ImGuiCol_Border] = surface1;
	colors[ImGuiCol_BorderShadow] = clear;

	// Title bars
	colors[ImGuiCol_TitleBg] = mantle;
	colors[ImGuiCol_TitleBgActive] = surface0;
	colors[ImGuiCol_TitleBgCollapsed] = mantle;

	// Frames (inputs, sliders, checkboxes), buttons, headers: one ladder
	colors[ImGuiCol_FrameBg] = surface0;
	colors[ImGuiCol_FrameBgHovered] = surface1;
	colors[ImGuiCol_FrameBgActive] = surface2;
	colors[ImGuiCol_Button] = surface0;
	colors[ImGuiCol_ButtonHovered] = surface1;
	colors[ImGuiCol_ButtonActive] = surface2;
	colors[ImGuiCol_Header] = surface0;
	colors[ImGuiCol_HeaderHovered] = surface1;
	colors[ImGuiCol_HeaderActive] = surface2;

	// Accent (sapphire)
	colors[ImGuiCol_CheckMark] = sapphire;
	colors[ImGuiCol_SliderGrab] = sapphire;
	colors[ImGuiCol_SliderGrabActive] = sapphire;
	colors[ImGuiCol_PlotLines] = sapphire;
	colors[ImGuiCol_PlotLinesHovered] = text;
	colors[ImGuiCol_PlotHistogram] = sapphire; // also progress bars
	colors[ImGuiCol_PlotHistogramHovered] = text;
	colors[ImGuiCol_NavCursor] = sapphire;
	colors[ImGuiCol_NavWindowingHighlight] = sapphire;
	colors[ImGuiCol_DragDropTarget] = sapphire;
	colors[ImGuiCol_DragDropTargetBg] = clear;
	colors[ImGuiCol_DockingPreview] = sapphire;
	colors[ImGuiCol_DockingEmptyBg] = base;

	// Separators, resize grips, scrollbars, tree lines
	colors[ImGuiCol_Separator] = surface1;
	colors[ImGuiCol_SeparatorHovered] = sapphire;
	colors[ImGuiCol_SeparatorActive] = sapphire;
	colors[ImGuiCol_ResizeGrip] = clear; // Hidden: child windows draw over the grip
	colors[ImGuiCol_ResizeGripHovered] = clear; // Same as above
	colors[ImGuiCol_ResizeGripActive] = clear; // Same as above
	colors[ImGuiCol_ScrollbarBg] = clear; // no track, just the grab
	colors[ImGuiCol_ScrollbarGrab] = surface2;
	colors[ImGuiCol_ScrollbarGrabHovered] = overlay0;
	colors[ImGuiCol_ScrollbarGrabActive] = overlay2;
	colors[ImGuiCol_TreeLines] = surface1;

	// Tabs (selected = brightest; accent line on focused docked tabs)
	colors[ImGuiCol_Tab] = surface0;
	colors[ImGuiCol_TabHovered] = surface1;
	colors[ImGuiCol_TabSelected] = surface2;
	colors[ImGuiCol_TabSelectedOverline] = sapphire;
	colors[ImGuiCol_TabDimmed] = surface0;
	colors[ImGuiCol_TabDimmedSelected] = surface1;
	colors[ImGuiCol_TabDimmedSelectedOverline] = clear;

	// Tables
	colors[ImGuiCol_TableHeaderBg] = surface0;
	colors[ImGuiCol_TableBorderStrong] = surface1;
	colors[ImGuiCol_TableBorderLight] = surface0;
	colors[ImGuiCol_TableRowBg] = clear;
	colors[ImGuiCol_TableRowBgAlt] = ImVec4(1.0f, 1.0f, 1.0f, 0.06f);

	// Misc
	colors[ImGuiCol_UnsavedMarker] = text;
	colors[ImGuiCol_NavWindowingDimBg] = dim;
	colors[ImGuiCol_ModalWindowDimBg] = dim;
#if IMGUI_VERSION_NUM >= 19280
	colors[ImGuiCol_CheckboxSelectedBg] = surface1; // checked checkbox background
#endif

	// Rounding
	style.WindowRounding = 6.0f;
	style.ChildRounding = 6.0f;
	style.FrameRounding = 4.0f;
	style.PopupRounding = 4.0f;
	style.ScrollbarRounding = 9.0f;
	style.GrabRounding = 4.0f;
	style.TabRounding = 4.0f;
#if IMGUI_VERSION_NUM >= 19290
	style.MenuItemRounding = 4.0f;
	style.SelectableRounding = 4.0f; // imgui discourages this: contiguous multi-selections render as separate pills. Set 0 if you use them.
#endif

	// Spacing
	style.WindowPadding = ImVec2(8.0f, 8.0f);
	style.FramePadding = ImVec2(5.0f, 3.0f);
	style.ItemSpacing = ImVec2(8.0f, 4.0f);
	style.ItemInnerSpacing = ImVec2(4.0f, 4.0f);
	style.IndentSpacing = 21.0f;
	style.ScrollbarSize = 14.0f;
	style.GrabMinSize = 10.0f;

	// Borders
	style.WindowBorderSize = 1.0f;
	style.ChildBorderSize = 1.0f;
	style.PopupBorderSize = 1.0f;
	style.FrameBorderSize = 0.0f;
	style.TabBorderSize = 0.0f;
	style.TabBarOverlineSize = 2.0f;
}

static MouseCursor imguiCursorToAnki(ImGuiMouseCursor imguiCursor)
{
#define ANKI_HANDLE(ak, imgui) \
	case imgui: \
		akCursor = MouseCursor::ak; \
		break;

	MouseCursor akCursor = MouseCursor::kCount;
	switch(imguiCursor)
	{
		ANKI_HANDLE(kArrow, ImGuiMouseCursor_Arrow)
		ANKI_HANDLE(kTextInput, ImGuiMouseCursor_TextInput)
		ANKI_HANDLE(kResizeAll, ImGuiMouseCursor_ResizeAll)
		ANKI_HANDLE(kResizeNS, ImGuiMouseCursor_ResizeNS)
		ANKI_HANDLE(kResizeEW, ImGuiMouseCursor_ResizeEW)
		ANKI_HANDLE(kResizeNESW, ImGuiMouseCursor_ResizeNESW)
		ANKI_HANDLE(kResizeNWSE, ImGuiMouseCursor_ResizeNWSE)
		ANKI_HANDLE(kHand, ImGuiMouseCursor_Hand)
		ANKI_HANDLE(kWait, ImGuiMouseCursor_Wait)
		ANKI_HANDLE(kProgress, ImGuiMouseCursor_Progress)
		ANKI_HANDLE(kNotAllowed, ImGuiMouseCursor_NotAllowed)
	default:
		break;
	}
#undef ANKI_HANDLE

	ANKI_ASSERT(akCursor != MouseCursor::kCount);
	return akCursor;
}

UiCanvas::~UiCanvas()
{
	if(m_imCtx)
	{
		ImGui::SetCurrentContext(m_imCtx);
		for(ImTextureData* tex : ImGui::GetPlatformIO().Textures)
		{
			ImTextureID it = tex->GetTexID();
			ANKI_ASSERT(it.m_textureIsRefcounted);
			TexturePtr pTex(it.m_texture);
			it.m_texture->release();
		}
		ImGui::SetCurrentContext(nullptr);

		ImGui::DestroyContext(m_imCtx);
	}
}

Error UiCanvas::init(UVec2 size)
{
	resize(size);

	// Create program
	ANKI_CHECK(ResourceManager::getSingleton().loadResource("ShaderBinaries/Ui.ankiprogbin", m_prog));

	for(U32 i = 0; i < kShaderCount; ++i)
	{
		const ShaderProgramResourceVariant* variant;
		ShaderProgramResourceVariantInitInfo variantInitInfo(m_prog);
		variantInitInfo.addMutation("TEXTURE_TYPE", i);
		m_prog->getOrCreateVariant(variantInitInfo, variant);
		m_grProgs[i].reset(&variant->getProgram());
	}

	// Sampler
	SamplerInitInfo samplerInit("UiCanvas");
	samplerInit.m_minMagFilter = SamplingFilter::kLinear;
	samplerInit.m_mipmapFilter = SamplingFilter::kLinear;
	samplerInit.m_addressing = SamplingAddressing::kRepeat;
	m_linearLinearRepeatSampler = GrManager::getSingleton().newSampler(samplerInit);

	samplerInit.m_minMagFilter = SamplingFilter::kNearest;
	samplerInit.m_mipmapFilter = SamplingFilter::kNearest;
	m_nearestNearestRepeatSampler = GrManager::getSingleton().newSampler(samplerInit);

	// Create the context
	m_imCtx = ImGui::CreateContext(nullptr);
	ImGui::SetCurrentContext(m_imCtx);

	ImGuiIO& io = ImGui::GetIO();
	io.IniFilename = nullptr;
	io.LogFilename = nullptr;
	io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures | ImGuiBackendFlags_HasMouseCursors;
	io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;

	// ImGui::StyleColorsLight();
	setCatppuccinMochaStyle();

	m_defaultFont = addFont("EngineAssets/UbuntuRegular.ttf");

	ImGui::SetCurrentContext(nullptr);

	return Error::kNone;
}

ImFont* UiCanvas::addFont(CString filepath)
{
	Array<CString, 1> filepaths = {filepath};
	return addFonts(filepaths);
}

ImFont* UiCanvas::addFonts(ConstWeakArray<CString> filepaths)
{
	ANKI_ASSERT(filepaths.getSize() > 0);
	ANKI_ASSERT(GImGui);
	ImFont* font = nullptr;

	U64 hash = filepaths[0].computeHash();
	for(U32 i = 1; i < filepaths.getSize(); ++i)
	{
		hash = appendHash(filepaths[i].getBegin(), filepaths[i].getLength(), hash);
	}

	auto it = m_fontCache.find(hash);
	if(it != m_fontCache.getEnd())
	{
		font = (*it).m_font;
	}
	else
	{
		UiDynamicArray<GenericResourcePtr> resources;
		resources.resize(filepaths.getSize());

		for(U32 i = 0; i < filepaths.getSize(); ++i)
		{
			if(ResourceManager::getSingleton().loadResource(filepaths[i], resources[i]))
			{
				ANKI_UI_LOGE("Failed to add font. Will use the default one");
				return m_defaultFont;
			}
		}

		for(U32 i = 0; i < filepaths.getSize(); ++i)
		{
			ConstWeakArray<U8> data = resources[i]->getData();

			const F32 someFontSize = 13.0f; // Doesn't matter

			ImFontConfig cfg;
			cfg.FontDataOwnedByAtlas = false;
			cfg.MergeMode = (i > 0);
			ImFont* newFont = ImGui::GetIO().Fonts->AddFontFromMemoryTTF(const_cast<U8*>(data.getBegin()), data.getSize(), someFontSize, &cfg);
			ANKI_ASSERT(font == nullptr || newFont == font);
			font = newFont;
			ANKI_ASSERT(font);
		}

		const FontCacheEntry entry = {font, std::move(resources)};
		m_fontCache.emplace(hash, entry);
	}

	return font;
}

void UiCanvas::handleInput()
{
	Input& in = Input::getSingleton();

	// Begin
	ImGui::SetCurrentContext(m_imCtx);
	ImGuiIO& io = ImGui::GetIO();

	// Handle mouse
	Array<U32, 4> viewport = {0, 0, m_size.x, m_size.y};
	Vec2 mousePosf = in.getMousePositionNdc() / 2.0f + 0.5f;
	mousePosf.y = 1.0f - mousePosf.y;
	const UVec2 mousePos(U32(mousePosf.x * F32(viewport[2])), U32(mousePosf.y * F32(viewport[3])));

	io.MousePos.x = F32(mousePos.x);
	io.MousePos.y = F32(mousePos.y);

	if(in.getMouseButton(MouseButton::kLeft) > 0)
	{
		io.AddMouseButtonEvent(0, true);
	}
	else if(in.getMouseButton(MouseButton::kLeft) < 0)
	{
		io.AddMouseButtonEvent(0, false);
	}

	if(in.getMouseButton(MouseButton::kRight) > 0)
	{
		io.AddMouseButtonEvent(1, true);
	}
	else if(in.getMouseButton(MouseButton::kRight) < 0)
	{
		io.AddMouseButtonEvent(1, false);
	}

	if(in.getMouseButton(MouseButton::kMiddle) > 0)
	{
		io.AddMouseButtonEvent(2, true);
	}
	else if(in.getMouseButton(MouseButton::kMiddle) < 0)
	{
		io.AddMouseButtonEvent(2, false);
	}

	if(in.getMouseButton(MouseButton::kScrollUp) > 0)
	{
		io.AddMouseWheelEvent(0.0f, 1.0f);
	}
	else if(in.getMouseButton(MouseButton::kScrollDown) > 0)
	{
		io.AddMouseWheelEvent(0.0f, -1.0f);
	}

	// io.KeyCtrl = (in.getKey(KeyCode::kLeftCtrl) || in.getKey(KeyCode::kRightCtrl));

// Handle keyboard
#define ANKI_HANDLE(ak, imgui) \
	if(in.getKey(ak) > 0) \
	{ \
		io.AddKeyEvent(imgui, true); \
	} \
	else if(in.getKey(ak) < 0) \
	{ \
		io.AddKeyEvent(imgui, false); \
	}

	ANKI_HANDLE(KeyCode::kTab, ImGuiKey_Tab)
	ANKI_HANDLE(KeyCode::kLeft, ImGuiKey_LeftArrow)
	ANKI_HANDLE(KeyCode::kRight, ImGuiKey_RightArrow)
	ANKI_HANDLE(KeyCode::kUp, ImGuiKey_UpArrow)
	ANKI_HANDLE(KeyCode::kDown, ImGuiKey_DownArrow)
	ANKI_HANDLE(KeyCode::kPageUp, ImGuiKey_PageUp)
	ANKI_HANDLE(KeyCode::kPageDown, ImGuiKey_PageDown)
	ANKI_HANDLE(KeyCode::kHome, ImGuiKey_Home)
	ANKI_HANDLE(KeyCode::kEnd, ImGuiKey_End)
	ANKI_HANDLE(KeyCode::kInsert, ImGuiKey_Insert)
	ANKI_HANDLE(KeyCode::kDelete, ImGuiKey_Delete)
	ANKI_HANDLE(KeyCode::kBackspace, ImGuiKey_Backspace)
	ANKI_HANDLE(KeyCode::kSpace, ImGuiKey_Space)
	ANKI_HANDLE(KeyCode::kReturn, ImGuiKey_Enter)
	// ANKI_HANDLE(KeyCode::RETURN2, ImGuiKey_Enter)
	ANKI_HANDLE(KeyCode::kEscape, ImGuiKey_Escape)
	ANKI_HANDLE(KeyCode::kA, ImGuiKey_A)
	ANKI_HANDLE(KeyCode::kC, ImGuiKey_C)
	ANKI_HANDLE(KeyCode::kV, ImGuiKey_V)
	ANKI_HANDLE(KeyCode::kX, ImGuiKey_X)
	ANKI_HANDLE(KeyCode::kY, ImGuiKey_Y)
	ANKI_HANDLE(KeyCode::kZ, ImGuiKey_Z)
	ANKI_HANDLE(KeyCode::kLeftCtrl, ImGuiKey_LeftCtrl)
	ANKI_HANDLE(KeyCode::kRightCtrl, ImGuiKey_RightCtrl)
#undef ANKI_HANDLE

#define ANKI_HANDLE(ak, imgui) \
	if(in.getKey(ak) > 0) \
	{ \
		io.AddKeyEvent(imgui, true); \
	} \
	else if(in.getKey(ak) < 0) \
	{ \
		io.AddKeyEvent(imgui, false); \
	}

	ANKI_HANDLE(KeyCode::kLeftCtrl, ImGuiMod_Ctrl)
	ANKI_HANDLE(KeyCode::kLeftShift, ImGuiMod_Shift)
	ANKI_HANDLE(KeyCode::kLeftAlt, ImGuiMod_Alt);
	ANKI_HANDLE(KeyCode::kReturn, ImGuiMod_Super);
#undef ANKI_HANDLE

	io.AddInputCharactersUTF8(in.getTextInput().cstr());

	const ImGuiMouseCursor imguiCursor = ImGui::GetMouseCursor();
	if(io.MouseDrawCursor || imguiCursor == ImGuiMouseCursor_None)
	{
		// Hide OS mouse cursor if imgui is drawing it or if it wants no cursor
		in.hideMouseCursor(true);
	}
	else
	{
		// Show OS mouse cursor
		in.hideMouseCursor(false);
		in.setMouseCursor(imguiCursorToAnki(imguiCursor));
	}

	// End
	ImGui::SetCurrentContext(nullptr);
}

void UiCanvas::beginBuilding()
{
	ImGui::SetCurrentContext(m_imCtx);

	ImGuiIO& io = ImGui::GetIO();
	io.DeltaTime = 1.0f / 60.0f;
	io.DisplaySize = Vec2(m_size);

	ImGui::NewFrame();
}

void UiCanvas::endBuilding()
{
	ImGui::Render();

	// Create the new textures
	m_texturesPendingUpload.destroy();
	ImDrawData& drawData = *ImGui::GetDrawData();
	if(drawData.Textures != nullptr)
	{
		for(ImTextureData* tex : *drawData.Textures)
		{
			const ImTextureStatus status = tex->Status;

			if(status == ImTextureStatus_OK)
			{
				continue;
			}

			if(status == ImTextureStatus_WantCreate)
			{
				TextureInitInfo init("ImGui requested");
				init.m_width = tex->Width;
				init.m_height = tex->Height;
				init.m_format = Format::kR8G8B8A8_Unorm;
				init.m_usage = TextureUsageBit::kSrvPixel | TextureUsageBit::kCopyDestination;

				TexturePtr aktex = GrManager::getSingleton().newTexture(init);
				ImTextureID id;
				id.m_texture = aktex.get();
				id.m_texture->retain();
				id.m_textureIsRefcounted = true;
				tex->SetTexID(id);

				tex->SetStatus(ImTextureStatus_OK);
			}

			if(status == ImTextureStatus_WantCreate || status == ImTextureStatus_WantUpdates)
			{
				const Bool isNew = status == ImTextureStatus_WantCreate;
				ImTextureID id = tex->GetTexID();

				UploadRequest req;
				req.m_rect.m_offsetX = isNew ? 0 : tex->UpdateRect.x;
				req.m_rect.m_offsetY = isNew ? 0 : tex->UpdateRect.y;
				req.m_rect.m_width = isNew ? tex->Width : tex->UpdateRect.w;
				req.m_rect.m_height = isNew ? tex->Height : tex->UpdateRect.h;
				req.m_texture = id.m_texture;
				req.m_isNew = isNew;

				const U32 uploadPitch = req.m_rect.m_width * U32(tex->BytesPerPixel);
				const U32 copyBufferSize = req.m_rect.m_height * uploadPitch;
				req.m_data.resize(copyBufferSize);
				for(U32 y = 0; y < req.m_rect.m_height; y++)
				{
					memcpy(&req.m_data[uploadPitch * y], tex->GetPixelsAt(req.m_rect.m_offsetX, req.m_rect.m_offsetY + y), uploadPitch);
				}

				m_texturesPendingUpload.emplaceBack(std::move(req));

				tex->SetStatus(ImTextureStatus_OK);
			}
			else if(status == ImTextureStatus_WantDestroy
					&& tex->UnusedFrames >= I32(kMaxFramesInFlight + 2)) // kMaxFramesInFlight + 2 to be 100% sure
			{
				ImTextureID id = tex->GetTexID();
				ANKI_ASSERT(id.m_textureIsRefcounted);

				TexturePtr pTex(id.m_texture);
				id.m_texture->release();

				tex->SetTexID(ImTextureID(ImTextureID_Invalid));

				tex->SetStatus(ImTextureStatus_Destroyed);
			}
		}
	}

	ImGui::SetCurrentContext(nullptr);
}

void UiCanvas::appendNonGraphicsCommands(CommandBuffer& cmdb) const
{
	for(const UploadRequest& req : m_texturesPendingUpload)
	{
		WeakArray<U8> mappedMem;
		const BufferView copyBuffer = RebarTransientMemoryPool::getSingleton().allocateCopyBuffer(req.m_data.getSize(), mappedMem);
		memcpy(mappedMem.getBegin(), req.m_data.getBegin(), req.m_data.getSizeInBytes());

		cmdb.copyBufferToTexture(copyBuffer, TextureView(req.m_texture, TextureSubresourceDesc::all()), req.m_rect);
	}
}

void UiCanvas::appendGraphicsCommands(CommandBuffer& cmdb) const
{
	ImGui::SetCurrentContext(m_imCtx);
	const ImDrawData& drawData = *ImGui::GetDrawData();

	// Allocate index and vertex buffers
	BufferView vertsToken, indicesToken;
	{
		if(drawData.TotalVtxCount == 0 || drawData.TotalIdxCount == 0)
		{
			return;
		}

		ImDrawVert* verts;
		vertsToken = RebarTransientMemoryPool::getSingleton().allocate(drawData.TotalVtxCount * sizeof(ImDrawVert), sizeof(F32), verts);
		ImDrawIdx* indices;
		indicesToken = RebarTransientMemoryPool::getSingleton().allocate(drawData.TotalIdxCount * sizeof(ImDrawIdx), sizeof(ImDrawIdx), indices);

		for(I32 n = 0; n < drawData.CmdLists.Size; ++n)
		{
			const ImDrawList& cmdList = *drawData.CmdLists[n];
			memcpy(verts, cmdList.VtxBuffer.Data, cmdList.VtxBuffer.Size * sizeof(ImDrawVert));
			memcpy(indices, cmdList.IdxBuffer.Data, cmdList.IdxBuffer.Size * sizeof(ImDrawIdx));
			verts += cmdList.VtxBuffer.Size;
			indices += cmdList.IdxBuffer.Size;
		}
	}

	cmdb.setBlendFactors(0, BlendFactor::kSrcAlpha, BlendFactor::kOneMinusSrcAlpha);
	cmdb.setCullMode(FaceSelectionBit::kNone);

	const F32 fbWidth = drawData.DisplaySize.x * drawData.FramebufferScale.x;
	const F32 fbHeight = drawData.DisplaySize.y * drawData.FramebufferScale.y;
	cmdb.setViewport(0, 0, U32(fbWidth), U32(fbHeight));

	cmdb.bindVertexBuffer(0, vertsToken, sizeof(ImDrawVert));
	cmdb.setVertexAttribute(VertexAttributeSemantic::kPosition, 0, Format::kR32G32_Sfloat, 0);
	cmdb.setVertexAttribute(VertexAttributeSemantic::kColor, 0, Format::kR8G8B8A8_Unorm, sizeof(Vec2) * 2);
	cmdb.setVertexAttribute(VertexAttributeSemantic::kTexCoord, 0, Format::kR32G32_Sfloat, sizeof(Vec2));

	cmdb.bindIndexBuffer(indicesToken, IndexType::kU16);

	// Will project scissor/clipping rectangles into framebuffer space
	const Vec2 clipOff = drawData.DisplayPos; // (0,0) unless using multi-viewports
	const Vec2 clipScale = drawData.FramebufferScale; // (1,1) unless using retina display which are often (2,2)

	// Render
	U32 vertOffset = 0;
	U32 idxOffset = 0;
	for(I32 n = 0; n < drawData.CmdLists.Size; n++)
	{
		const ImDrawList& cmdList = *drawData.CmdLists[n];
		for(I32 i = 0; i < cmdList.CmdBuffer.Size; i++)
		{
			const ImDrawCmd& pcmd = cmdList.CmdBuffer[i];
			if(pcmd.UserCallback)
			{
				// User callback (registered via ImDrawList::AddCallback), ignore
				ANKI_UI_LOGW("Got user callback. Will ignore");
			}
			else
			{
				// Project scissor/clipping rectangles into framebuffer space
				Vec4 clipRect;
				clipRect.x = (pcmd.ClipRect.x - clipOff.x) * clipScale.x;
				clipRect.y = (pcmd.ClipRect.y - clipOff.y) * clipScale.y;
				clipRect.z = (pcmd.ClipRect.z - clipOff.x) * clipScale.x;
				clipRect.w = (pcmd.ClipRect.w - clipOff.y) * clipScale.y;

				if(clipRect.x < fbWidth && clipRect.y < fbHeight && clipRect.z >= 0.0f && clipRect.w >= 0.0f)
				{
					// Negative offsets are illegal for vkCmdSetScissor
					if(clipRect.x < 0.0f)
					{
						clipRect.x = 0.0f;
					}
					if(clipRect.y < 0.0f)
					{
						clipRect.y = 0.0f;
					}

					// Apply scissor/clipping rectangle
					cmdb.setScissor(U32(clipRect.x), U32(clipRect.y), U32(clipRect.z - clipRect.x), U32(clipRect.w - clipRect.y));

					const ImTextureID texid = pcmd.GetTexID();
					const Bool hasTexture = texid.m_texture != nullptr;

					// Bind program
					if(hasTexture && texid.m_customProgram)
					{
						cmdb.bindShaderProgram(texid.m_customProgram);
					}
					else if(hasTexture)
					{
						cmdb.bindShaderProgram(m_grProgs[kRgbaTex].get());
					}
					else
					{
						cmdb.bindShaderProgram(m_grProgs[kNoTex].get());
					}

					// Bindings
					if(hasTexture)
					{
						cmdb.bindSampler(0, 0, (texid.m_pointSampling) ? m_nearestNearestRepeatSampler.get() : m_linearLinearRepeatSampler.get());
						cmdb.bindSrv(0, 0, TextureView(texid.m_texture, texid.m_textureSubresource));
					}

					// Push constants
					class PC
					{
					public:
						Vec4 m_transform;
						Array<U8, sizeof(AnKiImTextureID::m_extraFastConstants)> m_extra;
					} pc;
					pc.m_transform.x = 2.0f / drawData.DisplaySize.x;
					pc.m_transform.y = -2.0f / drawData.DisplaySize.y;
					pc.m_transform.z = (drawData.DisplayPos.x / drawData.DisplaySize.x) * 2.0f - 1.0f;
					pc.m_transform.w = -((drawData.DisplayPos.y / drawData.DisplaySize.y) * 2.0f - 1.0f);
					U32 extraFastConstantsSize = 0;
					if(hasTexture && texid.m_extraFastConstantsSize)
					{
						ANKI_ASSERT(texid.m_extraFastConstantsSize <= sizeof(texid.m_extraFastConstants));
						memcpy(&pc.m_extra[0], texid.m_extraFastConstants.getBegin(), texid.m_extraFastConstantsSize);

						extraFastConstantsSize = texid.m_extraFastConstantsSize;
					}
					cmdb.setFastConstants(&pc, sizeof(Vec4) + extraFastConstantsSize);

					// Draw
					cmdb.drawIndexed(PrimitiveTopology::kTriangles, pcmd.ElemCount, 1, idxOffset, vertOffset);
				}
			}
			idxOffset += pcmd.ElemCount;
		}
		vertOffset += cmdList.VtxBuffer.Size;
	}

	// Restore state
	cmdb.setBlendFactors(0, BlendFactor::kOne, BlendFactor::kZero);
	cmdb.setCullMode(FaceSelectionBit::kBack);

	ImGui::SetCurrentContext(nullptr);
}

} // end namespace anki
