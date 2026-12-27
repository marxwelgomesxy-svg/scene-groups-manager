#include "plugin-main.hpp"

#ifdef OSGM_WITH_OBS
#include <obs-module.h>
#include <util/bmem.h>
#include <QMainWindow>
#include <QMetaObject>
#include <QString>

OBS_DECLARE_MODULE()
OBS_MODULE_USE_DEFAULT_LOCALE("obs-scene-groups-manager", "pt-BR")

const char *obs_module_name(void)
{
	return "OBS Scene Groups Manager";
}

const char *obs_module_description(void)
{
	return "Gerenciador nativo de grupos de cenas com controle da Múltipla Tela e consumo automático pós-Programa.";
}
#endif

namespace osgm {

namespace {

PluginController *g_controller = nullptr;

std::string ResolveConfigFilePath()
{
#ifdef OSGM_WITH_OBS
	char *raw = obs_module_config_path("config.json");
	if (raw) {
		std::string path(raw);
		bfree(raw);
		return path;
	}
#endif
	return "obs-scene-groups-manager-config.json";
}

} // namespace

PluginController::PluginController()
	: multiview_ctrl_(collection_mgr_)
{
}

PluginController::~PluginController()
{
	Shutdown();
}

bool PluginController::Initialize()
{
	if (initialized_) {
		return true;
	}

	store_ = std::make_unique<PersistenceStore>(ResolveConfigFilePath());
	const LoadResult load_res = store_->Load();
	config_doc_ = load_res.document;

#ifdef OSGM_WITH_OBS
	DockCallbacks cbs;
	cbs.on_create_group = [this](const std::string &name) {
		auto res = manager_.CreateGroup(name, false);
		if (res.ok) {
			SaveConfigNow();
			if (dock_) {
				dock_->RefreshView();
			}
		}
		return res;
	};
	cbs.on_rename_group = [this](const std::string &gid,
				     const std::string &new_name) {
		auto res = manager_.RenameGroup(gid, new_name);
		if (res.ok) {
			SaveConfigNow();
			if (dock_) {
				dock_->RefreshView();
			}
		}
		return res;
	};
	cbs.on_delete_group = [this](const std::string &gid) {
		const bool ok = manager_.DeleteGroup(gid);
		if (ok) {
			SyncScenesAndMultiview(true);
			SaveConfigNow();
			if (dock_) {
				dock_->RefreshView();
			}
		}
		return ok;
	};
	cbs.on_set_group_active = [this](const std::string &gid, bool active) {
		if (manager_.SetGroupActive(gid, active)) {
			SyncScenesAndMultiview(true);
			SaveConfigNow();
			if (dock_) {
				dock_->RefreshView();
			}
		}
	};
	cbs.on_set_group_expanded = [this](const std::string &gid,
					   bool expanded) {
		if (manager_.SetGroupExpanded(gid, expanded)) {
			SaveConfigNow();
			if (dock_) {
				dock_->RefreshView();
			}
		}
	};
	cbs.on_update_group_scenes =
		[this](const std::string &gid,
		       const std::vector<std::string> &add_ids,
		       const std::vector<std::string> &remove_ids) {
			manager_.AddScenesToGroup(gid, add_ids);
			manager_.RemoveScenesFromGroup(gid, remove_ids);
			SyncScenesAndMultiview(true);
			SaveConfigNow();
			if (dock_) {
				dock_->RefreshView();
			}
		};
	cbs.on_restore_consumed = [this]() {
		manager_.RestoreAllConsumedScenes();
		SyncScenesAndMultiview(true);
		SaveConfigNow();
		if (dock_) {
			dock_->RefreshView();
		}
	};
	cbs.on_update_settings = [this](const PluginSettings &next) {
		config_doc_.settings = next;
		SaveConfigNow();
		if (dock_) {
			dock_->RefreshView();
		}
	};

	auto *main_window =
		static_cast<QMainWindow *>(obs_frontend_get_main_window());
	dock_ = new SceneGroupsDock(manager_, config_doc_.settings,
				    std::move(cbs), main_window);
	obs_frontend_add_dock(dock_);

	if (!load_res.warning_or_error.empty()) {
		dock_->ShowWarningBanner(
			QString::fromUtf8(load_res.warning_or_error.c_str()));
	}

	obs_frontend_add_event_callback(FrontendEventCallback, this);
	AttachGlobalSignals();
	AttachTransitionSignals();
#endif

	initialized_ = true;
	LoadConfigAndCollection(false);
	return true;
}

void PluginController::Shutdown()
{
	if (!initialized_ || shutting_down_) {
		return;
	}
	shutting_down_ = true;
	tracker_.Suspend();

#ifdef OSGM_WITH_OBS
	DetachTransitionSignals();
	DetachGlobalSignals();
	obs_frontend_remove_event_callback(FrontendEventCallback, this);
#endif

	SaveConfigNow();
	dock_ = nullptr; // Owned by OBS QMainWindow parent
	initialized_ = false;
}

void PluginController::LoadConfigAndCollection(bool establish_baseline)
{
	const std::string col_name = collection_mgr_.GetCurrentCollectionName();
	auto it = config_doc_.collections.find(col_name);
	if (it != config_doc_.collections.end()) {
		manager_.LoadCollection(it->second);
	} else {
		CollectionData empty;
		empty.collection_name = col_name;
		manager_.LoadCollection(empty);
	}

	const auto scenes = collection_mgr_.EnumerateScenes();
	manager_.SyncExistingScenes(scenes);

	const std::string prog_id =
		collection_mgr_.GetConfirmedProgramSceneId();
	const std::string prev_id = collection_mgr_.GetPreviewSceneId();
	const bool studio_on = collection_mgr_.IsStudioModeActive();

	manager_.SetProgramScene(prog_id);
	manager_.SetPreviewScene(prev_id);

	if (establish_baseline) {
		tracker_.InitializeBaseline(prog_id, prev_id, studio_on);
	}

	SyncScenesAndMultiview(establish_baseline);

#ifdef OSGM_WITH_OBS
	if (dock_) {
		dock_->RefreshView();
	}
#endif
}

void PluginController::SaveConfigNow()
{
	if (!store_) {
		return;
	}
	CollectionData col = manager_.ExportCollection();
	config_doc_.collections[col.collection_name] = std::move(col);
	const SaveResult sr = store_->Save(config_doc_);
	if (sr.ok) {
		manager_.ClearDirty();
	}
#ifdef OSGM_WITH_OBS
	else if (dock_) {
		dock_->ShowWarningBanner(
			QStringLiteral("Erro ao salvar configuração: %1")
				.arg(QString::fromUtf8(sr.error.c_str())));
	}
#endif
}

void PluginController::SyncScenesAndMultiview(bool apply_multiview)
{
	const auto scenes = collection_mgr_.EnumerateScenes();
	manager_.SyncExistingScenes(scenes);

	if (!apply_multiview) {
		return;
	}

	const auto report = manager_.ApplyToMultiview(
		multiview_ctrl_, config_doc_.settings.refresh_mode);
#ifdef OSGM_WITH_OBS
	if (dock_) {
		if (report.requires_manual_refresh_hint) {
			dock_->ShowMultiviewHint(
				QString::fromUtf8(report.message.c_str()));
		} else if (report.native_refresh_triggered) {
			dock_->ClearMultiviewHint();
		}
	}
#else
	(void)report;
#endif
}

void PluginController::AttachGlobalSignals()
{
#ifdef OSGM_WITH_OBS
	if (global_signals_attached_) {
		return;
	}
	signal_handler_t *sh = obs_get_signal_handler();
	if (sh) {
		signal_handler_connect(sh, "source_rename", SignalSourceRename,
				       this);
		signal_handler_connect(sh, "source_remove", SignalSourceRemove,
				       this);
		global_signals_attached_ = true;
	}
#endif
}

void PluginController::DetachGlobalSignals()
{
#ifdef OSGM_WITH_OBS
	if (!global_signals_attached_) {
		return;
	}
	signal_handler_t *sh = obs_get_signal_handler();
	if (sh) {
		signal_handler_disconnect(sh, "source_rename",
					  SignalSourceRename, this);
		signal_handler_disconnect(sh, "source_remove",
					  SignalSourceRemove, this);
	}
	global_signals_attached_ = false;
#endif
}

void PluginController::AttachTransitionSignals()
{
#ifdef OSGM_WITH_OBS
	DetachTransitionSignals();
	obs_source_t *tr = obs_frontend_get_current_transition();
	if (!tr) {
		return;
	}
	signal_handler_t *sh = obs_source_get_signal_handler(tr);
	if (sh) {
		signal_handler_connect(sh, "transition_start",
				       SignalTransitionStart, this);
		signal_handler_connect(sh, "transition_stop",
				       SignalTransitionStop, this);
		hooked_transition_ = tr;
	} else {
		obs_source_release(tr);
	}
#endif
}

void PluginController::DetachTransitionSignals()
{
#ifdef OSGM_WITH_OBS
	if (!hooked_transition_) {
		return;
	}
	signal_handler_t *sh =
		obs_source_get_signal_handler(hooked_transition_);
	if (sh) {
		signal_handler_disconnect(sh, "transition_start",
					  SignalTransitionStart, this);
		signal_handler_disconnect(sh, "transition_stop",
					  SignalTransitionStop, this);
	}
	obs_source_release(hooked_transition_);
	hooked_transition_ = nullptr;
#endif
}

void PluginController::HandleFrontendEvent(int event)
{
#ifdef OSGM_WITH_OBS
	if (shutting_down_) {
		return;
	}

	switch (static_cast<enum obs_frontend_event>(event)) {
	case OBS_FRONTEND_EVENT_FINISHED_LOADING:
		LoadConfigAndCollection(true);
		AttachTransitionSignals();
		break;

	case OBS_FRONTEND_EVENT_SCENE_COLLECTION_CHANGING:
	case OBS_FRONTEND_EVENT_SCENE_COLLECTION_CLEANUP:
		tracker_.Suspend();
		SaveConfigNow();
		break;

	case OBS_FRONTEND_EVENT_SCENE_COLLECTION_CHANGED:
		LoadConfigAndCollection(true);
		AttachTransitionSignals();
		break;

	case OBS_FRONTEND_EVENT_TRANSITION_CHANGED:
		AttachTransitionSignals();
		break;

	case OBS_FRONTEND_EVENT_STUDIO_MODE_ENABLED:
		tracker_.SetStudioMode(true);
		manager_.SetPreviewScene(collection_mgr_.GetPreviewSceneId());
		if (dock_) {
			dock_->RefreshView();
		}
		break;

	case OBS_FRONTEND_EVENT_STUDIO_MODE_DISABLED:
		tracker_.SetStudioMode(false);
		manager_.SetPreviewScene({});
		if (dock_) {
			dock_->RefreshView();
		}
		break;

	case OBS_FRONTEND_EVENT_PREVIEW_SCENE_CHANGED: {
		const std::string prev_id = collection_mgr_.GetPreviewSceneId();
		tracker_.OnPreviewChanged(prev_id);
		manager_.SetPreviewScene(prev_id);
		if (dock_) {
			dock_->RefreshView();
		}
		break;
	}

	case OBS_FRONTEND_EVENT_TRANSITION_STOPPED:
	case OBS_FRONTEND_EVENT_SCENE_CHANGED: {
		const std::string confirmed_prog =
			collection_mgr_.GetConfirmedProgramSceneId();
		const auto tr_res = tracker_.OnTransitionCompleted(
			confirmed_prog,
			config_doc_.settings.auto_consume_on_program_exit);
		manager_.SetProgramScene(tr_res.current_program_scene_id);
		manager_.SetPreviewScene(collection_mgr_.GetPreviewSceneId());

		bool consumed_any = false;
		if (!tr_res.scene_to_consume_id.empty()) {
			consumed_any = manager_.MarkSceneConsumed(
				tr_res.scene_to_consume_id,
				config_doc_.settings
					.consume_only_managed_scenes);
		}
		if (consumed_any) {
			SyncScenesAndMultiview(true);
			SaveConfigNow();
		} else {
			SyncScenesAndMultiview(false);
		}
		if (dock_) {
			dock_->RefreshView();
		}
		break;
	}

	case OBS_FRONTEND_EVENT_SCENE_LIST_CHANGED:
		SyncScenesAndMultiview(false);
		if (dock_) {
			dock_->RefreshView();
		}
		break;

	case OBS_FRONTEND_EVENT_EXIT:
		tracker_.Suspend();
		SaveConfigNow();
		exit_event_received_ = true;
		break;

	default:
		break;
	}
#else
	(void)event;
#endif
}

#ifdef OSGM_WITH_OBS
void PluginController::FrontendEventCallback(enum obs_frontend_event event,
					     void *private_data)
{
	auto *self = static_cast<PluginController *>(private_data);
	if (self) {
		self->HandleFrontendEvent(static_cast<int>(event));
	}
}

void PluginController::SignalSourceRename(void *data, calldata_t *cd)
{
	auto *self = static_cast<PluginController *>(data);
	if (!self || self->shutting_down_ || !self->dock_) {
		return;
	}
	auto *source = static_cast<obs_source_t *>(calldata_ptr(cd, "source"));
	if (!source || obs_source_get_type(source) != OBS_SOURCE_TYPE_SCENE) {
		return;
	}
	const std::string scene_id = CollectionManager::ReadSceneId(source);
	const char *new_name_raw = calldata_string(cd, "new_name");
	if (scene_id.empty() || !new_name_raw) {
		return;
	}
	const std::string new_name(new_name_raw);
	QMetaObject::invokeMethod(
		self->dock_,
		[self, scene_id, new_name]() {
			if (self->shutting_down_) {
				return;
			}
			self->manager_.OnSceneRenamed(scene_id, new_name);
			self->SaveConfigNow();
			if (self->dock_) {
				self->dock_->RefreshView();
			}
		},
		Qt::QueuedConnection);
}

void PluginController::SignalSourceRemove(void *data, calldata_t *cd)
{
	auto *self = static_cast<PluginController *>(data);
	if (!self || self->shutting_down_ || !self->dock_) {
		return;
	}
	auto *source = static_cast<obs_source_t *>(calldata_ptr(cd, "source"));
	if (!source || obs_source_get_type(source) != OBS_SOURCE_TYPE_SCENE) {
		return;
	}
	const std::string scene_id = CollectionManager::ReadSceneId(source);
	if (scene_id.empty()) {
		return;
	}
	QMetaObject::invokeMethod(
		self->dock_,
		[self, scene_id]() {
			if (self->shutting_down_) {
				return;
			}
			self->tracker_.OnSceneRemoved(scene_id);
			self->manager_.OnSceneRemoved(scene_id);
			self->SyncScenesAndMultiview(false);
			if (self->dock_) {
				self->dock_->RefreshView();
			}
		},
		Qt::QueuedConnection);
}

void PluginController::SignalTransitionStart(void *data, calldata_t *)
{
	auto *self = static_cast<PluginController *>(data);
	if (!self || self->shutting_down_ || !self->dock_) {
		return;
	}
	QMetaObject::invokeMethod(
		self->dock_,
		[self]() {
			if (self->shutting_down_) {
				return;
			}
			const std::string prog_id =
				self->collection_mgr_
					.GetConfirmedProgramSceneId();
			self->tracker_.OnTransitionStarted(prog_id);
		},
		Qt::QueuedConnection);
}

void PluginController::SignalTransitionStop(void *data, calldata_t *)
{
	auto *self = static_cast<PluginController *>(data);
	if (!self || self->shutting_down_ || !self->dock_) {
		return;
	}
	QMetaObject::invokeMethod(
		self->dock_,
		[self]() {
			if (self->shutting_down_) {
				return;
			}
			self->HandleFrontendEvent(
				OBS_FRONTEND_EVENT_TRANSITION_STOPPED);
		},
		Qt::QueuedConnection);
}
#endif

} // namespace osgm

#ifdef OSGM_WITH_OBS
bool obs_module_load(void)
{
	osgm::g_controller = new osgm::PluginController();
	return osgm::g_controller->Initialize();
}

void obs_module_unload(void)
{
	if (osgm::g_controller) {
		osgm::g_controller->Shutdown();
		delete osgm::g_controller;
		osgm::g_controller = nullptr;
	}
}
#endif
