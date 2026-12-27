#pragma once

#include "models/plugin-settings.hpp"
#include "multiview-controller.hpp"

#include <string>
#include <unordered_map>
#include <vector>

#ifdef OSGM_WITH_OBS
#include <obs.h>
#include <obs-frontend-api.h>
#endif

namespace osgm {

class CollectionManager : public IMultiviewBackend {
public:
	static constexpr const char *kSceneIdPrivateKey = "osgm_scene_id";
	static constexpr const char *kShowInMultiviewKey = "show_in_multiview";

	CollectionManager() = default;
	~CollectionManager() override = default;

	// Queries active scene collection name from OBS 27.2.4.
	std::string GetCurrentCollectionName() const;

	// Enumerates all scenes in the active collection and ensures each scene
	// has a persistent plugin-scoped UUID in obs_source_get_private_settings.
	std::vector<SceneDescriptor> EnumerateScenes();

	// Queries confirmed Program scene ID (cross-checks output channel 0
	// against obs_frontend_get_current_scene to avoid Studio Mode races).
	std::string GetConfirmedProgramSceneId();

	// Queries Preview scene ID (returns empty string if Studio Mode is off).
	std::string GetPreviewSceneId();

	// Checks Studio Mode state via obs_frontend_preview_program_mode_active.
	bool IsStudioModeActive() const;

	// Lookup/assign stable ID for an obs_source_t* pointer (OBS builds only).
#ifdef OSGM_WITH_OBS
	static std::string EnsureSceneId(obs_source_t *source);
	static std::string ReadSceneId(obs_source_t *source);
	static bool ReadShowInMultiview(obs_source_t *source);
	static bool WriteShowInMultiview(obs_source_t *source, bool visible);
	obs_source_t *AcquireSceneById(const std::string &scene_id) const;
#endif

	// IMultiviewBackend implementation
	bool GetShowInMultiview(const std::string &scene_id,
				bool &out_visible) const override;
	bool SetShowInMultiview(const std::string &scene_id,
				bool visible) override;
	bool SceneExists(const std::string &scene_id) const override;
	bool TryRefreshNativeMultiview(MultiviewRefreshMode mode) override;

	void RefreshCache(const std::vector<SceneDescriptor> &scenes);

private:
	std::unordered_map<std::string, SceneDescriptor> cached_scenes_;
};

} // namespace osgm
