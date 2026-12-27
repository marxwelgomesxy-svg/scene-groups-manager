#pragma once

#include "collection-manager.hpp"
#include "models/plugin-settings.hpp"
#include "multiview-controller.hpp"
#include "persistence.hpp"
#include "scene-groups-dock.hpp"
#include "scene-groups-manager.hpp"
#include "scene-tracker.hpp"

#ifdef OSGM_WITH_OBS
#include <obs.h>
#include <obs-frontend-api.h>
#include <callback/signal.h>
#endif

#include <memory>
#include <string>

namespace osgm {

class PluginController {
public:
	PluginController();
	~PluginController();

	bool Initialize();
	void Shutdown();

#ifdef OSGM_WITH_OBS
	static void FrontendEventCallback(enum obs_frontend_event event,
					  void *private_data);
	static void SignalSourceRename(void *data, calldata_t *cd);
	static void SignalSourceRemove(void *data, calldata_t *cd);
	static void SignalTransitionStart(void *data, calldata_t *cd);
	static void SignalTransitionStop(void *data, calldata_t *cd);
#endif

private:
	void HandleFrontendEvent(int event);
	void LoadConfigAndCollection(bool establish_baseline);
	void SaveConfigNow();
	void SyncScenesAndMultiview(bool apply_multiview);
	void AttachTransitionSignals();
	void DetachTransitionSignals();
	void AttachGlobalSignals();
	void DetachGlobalSignals();

	std::unique_ptr<PersistenceStore> store_;
	PluginConfigDocument config_doc_;
	CollectionManager collection_mgr_;
	MultiviewController multiview_ctrl_;
	SceneGroupsManager manager_;
	SceneTracker tracker_;
	SceneGroupsDock *dock_ = nullptr;
	bool initialized_ = false;
	bool exit_event_received_ = false;
	bool shutting_down_ = false;
	bool global_signals_attached_ = false;
#ifdef OSGM_WITH_OBS
	obs_source_t *hooked_transition_ = nullptr;
#endif
};

} // namespace osgm
