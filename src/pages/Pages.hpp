#pragma once

#include "../backend/BackendInterface.hpp"
#include "../config/Config.hpp"

struct BackendStatus;

// One render function per navigation category.
// Each page is composed exclusively from the reusable UI:: components.
void RenderHomeTab(AppConfig& cfg, IBackend& backend);
void RenderCombatTab(AppConfig& cfg);
void RenderVisualsTab(AppConfig& cfg);
void RenderMovementTab(AppConfig& cfg);
void RenderPlayerTab(AppConfig& cfg);
void RenderMiscTab(AppConfig& cfg);
void RenderSettingsTab(AppConfig& cfg);
void RenderConfigurationsTab(AppConfig& cfg, ConfigManager& configs);
