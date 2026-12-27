#pragma once

#include "models/plugin-settings.hpp"
#include "models/scene-group.hpp"
#include "models/scene-state.hpp"
#include "multiview-controller.hpp"

#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace osgm {

struct GroupOperationResult {
	bool ok = false;
	std::string error;
	std::string group_id;
};

class SceneGroupsManager {
public:
	SceneGroupsManager() = default;

	// Collection lifecycle
	void LoadCollection(const CollectionData &data);
	CollectionData ExportCollection() const;
	const std::string &collection_name() const { return collection_name_; }

	// Scene catalog sync (from OBS or test backend)
	void SyncExistingScenes(const std::vector<SceneDescriptor> &scenes);
	void OnSceneRenamed(const std::string &scene_id,
			    const std::string &new_name);
	void OnSceneRemoved(const std::string &scene_id);

	// Runtime Program/Preview state (does not mutate groups)
	void SetProgramScene(const std::string &scene_id);
	void SetPreviewScene(const std::string &scene_id);
	const std::string &program_scene_id() const { return program_scene_id_; }
	const std::string &preview_scene_id() const { return preview_scene_id_; }

	// Group CRUD
	GroupOperationResult CreateGroup(const std::string &name,
					 bool start_active = false);
	GroupOperationResult RenameGroup(const std::string &group_id,
					 const std::string &new_name);
	bool DeleteGroup(const std::string &group_id);
	bool SetGroupActive(const std::string &group_id, bool active);
	bool SetGroupExpanded(const std::string &group_id, bool expanded);

	// Scene membership (N:N)
	bool AddSceneToGroup(const std::string &group_id,
			     const std::string &scene_id,
			     const std::string &scene_name = "");
	int AddScenesToGroup(const std::string &group_id,
			     const std::vector<std::string> &scene_ids);
	bool RemoveSceneFromGroup(const std::string &group_id,
				  const std::string &scene_id);
	int RemoveScenesFromGroup(const std::string &group_id,
				  const std::vector<std::string> &scene_ids);

	// Queries
	const std::vector<SceneGroup> &groups() const { return groups_; }
	const SceneGroup *FindGroup(const std::string &group_id) const;
	bool IsSceneManaged(const std::string &scene_id) const;
	bool IsSceneConsumed(const std::string &scene_id) const;
	bool IsSceneInAnyActiveGroup(const std::string &scene_id) const;
	int ActiveGroupCountForScene(const std::string &scene_id) const;
	int TotalGroupCountForScene(const std::string &scene_id) const;
	bool SceneExists(const std::string &scene_id) const;
	std::string ResolveSceneName(const std::string &scene_id) const;
	size_t ConsumedCount() const { return consumed_scene_ids_.size(); }

	// Availability calculation
	bool ComputeEffectiveVisibility(const std::string &scene_id,
					bool &out_is_managed) const;
	SceneViewInfo BuildSceneViewInfo(const std::string &scene_id) const;
	std::vector<SceneViewInfo> BuildGroupSceneViews(
		const std::string &group_id,
		const std::string &filter_text = "") const;
	std::vector<SceneDescriptor> ExistingScenes() const;

	// Consumption & manual restoration
	// Returns true if newly marked consumed.
	bool MarkSceneConsumed(const std::string &scene_id,
			       bool only_if_managed = true);
	// Clears all consumed states and returns count restored.
	size_t RestoreAllConsumedScenes();

	// Syncs all managed existing scenes to MultiviewController.
	std::vector<std::pair<std::string, bool>> BuildDesiredMultiviewStates()
		const;
	MultiviewSyncReport ApplyToMultiview(
		MultiviewController &controller,
		MultiviewRefreshMode refresh_mode) const;

	// Dirty state tracking for persistence
	bool is_dirty() const { return dirty_; }
	void ClearDirty() { dirty_ = false; }

private:
	SceneGroup *FindGroupMutable(const std::string &group_id);
	static std::string Trim(const std::string &s);
	static std::string ToLowerAscii(const std::string &s);

	std::string collection_name_ = "Default";
	std::vector<SceneGroup> groups_;
	std::unordered_set<std::string> consumed_scene_ids_;
	std::unordered_map<std::string, std::string> known_scene_names_;
	std::unordered_map<std::string, SceneDescriptor> existing_scenes_;
	std::vector<std::string> existing_scene_order_;
	std::string program_scene_id_;
	std::string preview_scene_id_;
	bool dirty_ = false;
};

} // namespace osgm
