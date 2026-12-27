#pragma once

#include "models/plugin-settings.hpp"

#include <string>
#include <vector>

namespace osgm {

struct SceneDescriptor {
	std::string id;
	std::string name;
	bool show_in_multiview = true;
};

struct MultiviewSyncReport {
	int scenes_evaluated = 0;
	int scenes_updated = 0;
	int scenes_protected_program = 0;
	int scenes_missing = 0;
	bool native_refresh_triggered = false;
	bool requires_manual_refresh_hint = false;
	std::string message;
};

// Abstract backend enabling strict unit testing without libobs/Qt runtime
class IMultiviewBackend {
public:
	virtual ~IMultiviewBackend() = default;
	virtual bool GetShowInMultiview(const std::string &scene_id,
					bool &out_visible) const = 0;
	virtual bool SetShowInMultiview(const std::string &scene_id,
					bool visible) = 0;
	virtual bool SceneExists(const std::string &scene_id) const = 0;
	virtual bool TryRefreshNativeMultiview(MultiviewRefreshMode mode) = 0;
};

class MultiviewController {
public:
	explicit MultiviewController(IMultiviewBackend &backend);

	// Applies show_in_multiview to a single scene while strictly protecting
	// the currently aired Program scene from being hidden.
	bool ApplySceneVisibility(const std::string &scene_id,
				  bool desired_visible,
				  const std::string &current_program_scene_id,
				  bool &out_was_protected,
				  bool &out_changed);

	// Applies visibility map to all managed scenes and attempts safe refresh.
	MultiviewSyncReport ApplyBatch(
		const std::vector<std::pair<std::string, bool>> &desired_states,
		const std::string &current_program_scene_id,
		MultiviewRefreshMode refresh_mode);

	bool last_refresh_confirmed() const { return last_refresh_confirmed_; }

private:
	IMultiviewBackend &backend_;
	bool last_refresh_confirmed_ = false;
};

} // namespace osgm
