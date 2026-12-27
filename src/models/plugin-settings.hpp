#pragma once

#include "scene-group.hpp"

#include <string>
#include <vector>

namespace osgm {

enum class MultiviewRefreshMode {
	SafePrivateSettingsOnly = 0,
	SafeQtWindowRefresh = 1,
	ManualNotifyOnly = 2
};

struct PluginSettings {
	bool auto_consume_on_program_exit = true;
	bool consume_only_managed_scenes = true;
	bool confirm_before_restore = true;
	bool confirm_before_delete_group = true;
	bool hide_missing_scenes_by_default = false;
	MultiviewRefreshMode refresh_mode =
		MultiviewRefreshMode::SafeQtWindowRefresh;
};

struct CollectionData {
	std::string collection_name;
	std::vector<SceneGroup> groups;
	std::vector<std::string> consumed_scene_ids;
	std::vector<SceneRegistryEntry> known_scenes;
	bool has_unsaved_changes = false;
};

} // namespace osgm
