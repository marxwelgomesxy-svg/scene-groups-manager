#include "collection-manager.hpp"

#include "utils/uuid-generator.hpp"

#ifdef OSGM_WITH_OBS
#include <util/bmem.h>
#include <QApplication>
#include <QMetaObject>
#include <QString>
#include <QWidget>
#include <QWidgetList>
#endif

namespace osgm {

#ifdef OSGM_WITH_OBS
namespace {

struct ObsSourceGuard {
	obs_source_t *ptr = nullptr;
	explicit ObsSourceGuard(obs_source_t *p) : ptr(p) {}
	~ObsSourceGuard()
	{
		if (ptr) {
			obs_source_release(ptr);
		}
	}
	ObsSourceGuard(const ObsSourceGuard &) = delete;
	ObsSourceGuard &operator=(const ObsSourceGuard &) = delete;
};

struct ObsDataGuard {
	obs_data_t *ptr = nullptr;
	explicit ObsDataGuard(obs_data_t *p) : ptr(p) {}
	~ObsDataGuard()
	{
		if (ptr) {
			obs_data_release(ptr);
		}
	}
	ObsDataGuard(const ObsDataGuard &) = delete;
	ObsDataGuard &operator=(const ObsDataGuard &) = delete;
};

struct ObsSourceListGuard {
	struct obs_frontend_source_list list = {};
	~ObsSourceListGuard() { obs_frontend_source_list_free(&list); }
};

struct BfreeStringGuard {
	char *ptr = nullptr;
	explicit BfreeStringGuard(char *p) : ptr(p) {}
	~BfreeStringGuard()
	{
		if (ptr) {
			bfree(ptr);
		}
	}
	BfreeStringGuard(const BfreeStringGuard &) = delete;
	BfreeStringGuard &operator=(const BfreeStringGuard &) = delete;
};

bool LooksLikeMultiviewWindow(const QWidget *w)
{
	if (!w || !w->isVisible()) {
		return false;
	}
	const QString title = w->windowTitle().toLower();
	const QString obj = w->objectName().toLower();
	const QString cls = QString::fromLatin1(w->metaObject()->className());
	if (cls == QLatin1String("OBSProjector") &&
	    (title.contains(QLatin1String("multiview")) ||
	     title.contains(QLatin1String("múltipla")) ||
	     title.contains(QLatin1String("multipla")) ||
	     obj.contains(QLatin1String("multiview")))) {
		return true;
	}
	return title.contains(QLatin1String("multiview")) &&
	       obj.contains(QLatin1String("projector"));
}

} // namespace

std::string CollectionManager::EnsureSceneId(obs_source_t *source)
{
	if (!source) {
		return {};
	}
	ObsDataGuard priv(obs_source_get_private_settings(source));
	if (!priv.ptr) {
		return {};
	}
	const char *existing =
		obs_data_get_string(priv.ptr, kSceneIdPrivateKey);
	if (existing && existing[0] != '\0') {
		return std::string(existing);
	}
	const std::string generated = GenerateUuidV4();
	obs_data_set_string(priv.ptr, kSceneIdPrivateKey, generated.c_str());
	return generated;
}

std::string CollectionManager::ReadSceneId(obs_source_t *source)
{
	if (!source) {
		return {};
	}
	ObsDataGuard priv(obs_source_get_private_settings(source));
	if (!priv.ptr) {
		return {};
	}
	const char *existing =
		obs_data_get_string(priv.ptr, kSceneIdPrivateKey);
	return (existing && existing[0] != '\0') ? std::string(existing)
						 : std::string();
}

bool CollectionManager::ReadShowInMultiview(obs_source_t *source)
{
	if (!source) {
		return true;
	}
	ObsDataGuard priv(obs_source_get_private_settings(source));
	if (!priv.ptr) {
		return true;
	}
	obs_data_set_default_bool(priv.ptr, kShowInMultiviewKey, true);
	return obs_data_get_bool(priv.ptr, kShowInMultiviewKey);
}

bool CollectionManager::WriteShowInMultiview(obs_source_t *source, bool visible)
{
	if (!source) {
		return false;
	}
	ObsDataGuard priv(obs_source_get_private_settings(source));
	if (!priv.ptr) {
		return false;
	}
	obs_data_set_bool(priv.ptr, kShowInMultiviewKey, visible);
	return true;
}

obs_source_t *CollectionManager::AcquireSceneById(
	const std::string &scene_id) const
{
	if (scene_id.empty()) {
		return nullptr;
	}
	ObsSourceListGuard scenes;
	obs_frontend_get_scenes(&scenes.list);
	for (size_t i = 0; i < scenes.list.sources.num; ++i) {
		obs_source_t *src = scenes.list.sources.array[i];
		if (!src) {
			continue;
		}
		if (ReadSceneId(src) == scene_id) {
			obs_source_addref(src);
			return src;
		}
	}
	return nullptr;
}
#endif

std::string CollectionManager::GetCurrentCollectionName() const
{
#ifdef OSGM_WITH_OBS
	BfreeStringGuard col(obs_frontend_get_current_scene_collection());
	if (col.ptr && col.ptr[0] != '\0') {
		return std::string(col.ptr);
	}
#endif
	return "Default";
}

std::vector<SceneDescriptor> CollectionManager::EnumerateScenes()
{
	std::vector<SceneDescriptor> out;
#ifdef OSGM_WITH_OBS
	ObsSourceListGuard scenes;
	obs_frontend_get_scenes(&scenes.list);
	out.reserve(scenes.list.sources.num);

	for (size_t i = 0; i < scenes.list.sources.num; ++i) {
		obs_source_t *src = scenes.list.sources.array[i];
		if (!src) {
			continue;
		}
		SceneDescriptor desc;
		desc.id = EnsureSceneId(src);
		const char *nm = obs_source_get_name(src);
		desc.name = nm ? nm : "";
		desc.show_in_multiview = ReadShowInMultiview(src);
		out.push_back(std::move(desc));
	}
#endif
	RefreshCache(out);
	return out;
}

std::string CollectionManager::GetConfirmedProgramSceneId()
{
#ifdef OSGM_WITH_OBS
	// Primary check: output channel 0 holds the live transition or scene.
	ObsSourceGuard output(obs_get_output_source(0));
	if (output.ptr) {
		const enum obs_source_type t = obs_source_get_type(output.ptr);
		if (t == OBS_SOURCE_TYPE_SCENE) {
			return EnsureSceneId(output.ptr);
		}
		if (t == OBS_SOURCE_TYPE_TRANSITION) {
			ObsSourceGuard active(
				obs_transition_get_active_source(output.ptr));
			if (active.ptr &&
			    obs_source_get_type(active.ptr) ==
				    OBS_SOURCE_TYPE_SCENE) {
				return EnsureSceneId(active.ptr);
			}
		}
	}

	// Secondary fallback: obs_frontend_get_current_scene() returns Program.
	ObsSourceGuard current(obs_frontend_get_current_scene());
	if (current.ptr) {
		return EnsureSceneId(current.ptr);
	}
#endif
	return {};
}

std::string CollectionManager::GetPreviewSceneId()
{
#ifdef OSGM_WITH_OBS
	if (!obs_frontend_preview_program_mode_active()) {
		return {};
	}
	ObsSourceGuard preview(obs_frontend_get_current_preview_scene());
	if (preview.ptr) {
		return EnsureSceneId(preview.ptr);
	}
#endif
	return {};
}

bool CollectionManager::IsStudioModeActive() const
{
#ifdef OSGM_WITH_OBS
	return obs_frontend_preview_program_mode_active();
#else
	return false;
#endif
}

bool CollectionManager::GetShowInMultiview(const std::string &scene_id,
					   bool &out_visible) const
{
#ifdef OSGM_WITH_OBS
	ObsSourceGuard src(AcquireSceneById(scene_id));
	if (src.ptr) {
		out_visible = ReadShowInMultiview(src.ptr);
		return true;
	}
	return false;
#else
	auto it = cached_scenes_.find(scene_id);
	if (it == cached_scenes_.end()) {
		return false;
	}
	out_visible = it->second.show_in_multiview;
	return true;
#endif
}

bool CollectionManager::SetShowInMultiview(const std::string &scene_id,
					   bool visible)
{
#ifdef OSGM_WITH_OBS
	ObsSourceGuard src(AcquireSceneById(scene_id));
	if (!src.ptr) {
		return false;
	}
	const bool ok = WriteShowInMultiview(src.ptr, visible);
	if (ok) {
		auto it = cached_scenes_.find(scene_id);
		if (it != cached_scenes_.end()) {
			it->second.show_in_multiview = visible;
		}
	}
	return ok;
#else
	auto it = cached_scenes_.find(scene_id);
	if (it == cached_scenes_.end()) {
		return false;
	}
	it->second.show_in_multiview = visible;
	return true;
#endif
}

bool CollectionManager::SceneExists(const std::string &scene_id) const
{
	return cached_scenes_.count(scene_id) > 0;
}

bool CollectionManager::TryRefreshNativeMultiview(MultiviewRefreshMode mode)
{
	if (mode != MultiviewRefreshMode::SafeQtWindowRefresh) {
		return false;
	}

#ifdef OSGM_WITH_OBS
	// Non-invasive best-effort Qt probe only:
	// NEVER accesses OBS internal structs, vtables, or binary patches.
	// In OBS 27.2.4, OBSProjector::UpdateMultiview is not guaranteed to be
	// exposed as a Qt slot, so QMetaObject::invokeMethod safely returns
	// false when unavailable.
	bool invoked_slot = false;
	const QWidgetList widgets = QApplication::topLevelWidgets();
	for (QWidget *w : widgets) {
		if (!LooksLikeMultiviewWindow(w)) {
			continue;
		}
		if (QMetaObject::invokeMethod(w, "UpdateMultiview",
					      Qt::QueuedConnection)) {
			invoked_slot = true;
		}
		w->update();
	}
	return invoked_slot;
#else
	return false;
#endif
}

void CollectionManager::RefreshCache(const std::vector<SceneDescriptor> &scenes)
{
	cached_scenes_.clear();
	for (const auto &s : scenes) {
		if (!s.id.empty()) {
			cached_scenes_[s.id] = s;
		}
	}
}

} // namespace osgm
