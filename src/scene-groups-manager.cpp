#include "scene-groups-manager.hpp"

#include "utils/uuid-generator.hpp"

#include <algorithm>
#include <cctype>

namespace osgm {

std::string SceneGroupsManager::Trim(const std::string &s)
{
	size_t start = 0;
	while (start < s.size() &&
	       std::isspace(static_cast<unsigned char>(s[start]))) {
		++start;
	}
	size_t end = s.size();
	while (end > start &&
	       std::isspace(static_cast<unsigned char>(s[end - 1]))) {
		--end;
	}
	return s.substr(start, end - start);
}

std::string SceneGroupsManager::ToLowerAscii(const std::string &s)
{
	std::string out = s;
	std::transform(out.begin(), out.end(), out.begin(), [](unsigned char c) {
		return static_cast<char>(std::tolower(c));
	});
	return out;
}

void SceneGroupsManager::LoadCollection(const CollectionData &data)
{
	collection_name_ =
		data.collection_name.empty() ? "Default" : data.collection_name;
	groups_ = data.groups;
	consumed_scene_ids_.clear();
	for (const auto &id : data.consumed_scene_ids) {
		if (!id.empty()) {
			consumed_scene_ids_.insert(id);
		}
	}
	known_scene_names_.clear();
	for (const auto &entry : data.known_scenes) {
		if (!entry.id.empty()) {
			known_scene_names_[entry.id] = entry.last_known_name;
		}
	}
	dirty_ = false;
}

CollectionData SceneGroupsManager::ExportCollection() const
{
	CollectionData data;
	data.collection_name = collection_name_;
	data.groups = groups_;

	data.consumed_scene_ids.assign(consumed_scene_ids_.begin(),
				       consumed_scene_ids_.end());
	std::sort(data.consumed_scene_ids.begin(),
		  data.consumed_scene_ids.end());

	std::unordered_set<std::string> referenced;
	for (const auto &g : groups_) {
		for (const auto &sid : g.scene_ids) {
			referenced.insert(sid);
		}
	}
	for (const auto &sid : consumed_scene_ids_) {
		referenced.insert(sid);
	}
	for (const auto &kv : known_scene_names_) {
		if (referenced.count(kv.first) > 0) {
			data.known_scenes.push_back({kv.first, kv.second});
		}
	}
	std::sort(data.known_scenes.begin(), data.known_scenes.end(),
		  [](const SceneRegistryEntry &a,
		     const SceneRegistryEntry &b) { return a.id < b.id; });
	data.has_unsaved_changes = dirty_;
	return data;
}

void SceneGroupsManager::SyncExistingScenes(
	const std::vector<SceneDescriptor> &scenes)
{
	existing_scenes_.clear();
	existing_scene_order_.clear();
	for (const auto &s : scenes) {
		if (s.id.empty()) {
			continue;
		}
		existing_scenes_[s.id] = s;
		existing_scene_order_.push_back(s.id);
		known_scene_names_[s.id] = s.name;
	}
}

void SceneGroupsManager::OnSceneRenamed(const std::string &scene_id,
					const std::string &new_name)
{
	if (scene_id.empty()) {
		return;
	}
	auto it = existing_scenes_.find(scene_id);
	if (it != existing_scenes_.end()) {
		it->second.name = new_name;
	}
	known_scene_names_[scene_id] = new_name;
	dirty_ = true;
}

void SceneGroupsManager::OnSceneRemoved(const std::string &scene_id)
{
	if (scene_id.empty()) {
		return;
	}
	existing_scenes_.erase(scene_id);
	existing_scene_order_.erase(
		std::remove(existing_scene_order_.begin(),
			    existing_scene_order_.end(), scene_id),
		existing_scene_order_.end());
	// Preserve group associations and consumed record so user never loses
	// configuration silently; UI displays the scene as "Inexistente".
	if (program_scene_id_ == scene_id) {
		program_scene_id_.clear();
	}
	if (preview_scene_id_ == scene_id) {
		preview_scene_id_.clear();
	}
}

void SceneGroupsManager::SetProgramScene(const std::string &scene_id)
{
	program_scene_id_ = scene_id;
}

void SceneGroupsManager::SetPreviewScene(const std::string &scene_id)
{
	preview_scene_id_ = scene_id;
}

GroupOperationResult SceneGroupsManager::CreateGroup(const std::string &name,
						     bool start_active)
{
	GroupOperationResult res;
	const std::string trimmed = Trim(name);
	if (trimmed.empty()) {
		res.error = "O nome do grupo não pode ser vazio.";
		return res;
	}
	const std::string lower = ToLowerAscii(trimmed);
	for (const auto &g : groups_) {
		if (ToLowerAscii(g.name) == lower) {
			res.error = "Já existe um grupo com esse nome.";
			return res;
		}
	}

	SceneGroup group;
	group.id = GenerateUuidV4();
	group.name = trimmed;
	group.active = start_active;
	group.expanded = true;
	groups_.push_back(std::move(group));
	dirty_ = true;

	res.ok = true;
	res.group_id = groups_.back().id;
	return res;
}

GroupOperationResult SceneGroupsManager::RenameGroup(
	const std::string &group_id, const std::string &new_name)
{
	GroupOperationResult res;
	SceneGroup *group = FindGroupMutable(group_id);
	if (!group) {
		res.error = "Grupo não encontrado.";
		return res;
	}
	const std::string trimmed = Trim(new_name);
	if (trimmed.empty()) {
		res.error = "O nome do grupo não pode ser vazio.";
		return res;
	}
	const std::string lower = ToLowerAscii(trimmed);
	for (const auto &g : groups_) {
		if (g.id != group_id && ToLowerAscii(g.name) == lower) {
			res.error = "Já existe outro grupo com esse nome.";
			return res;
		}
	}

	group->name = trimmed;
	dirty_ = true;
	res.ok = true;
	res.group_id = group_id;
	return res;
}

bool SceneGroupsManager::DeleteGroup(const std::string &group_id)
{
	auto it = std::find_if(groups_.begin(), groups_.end(),
			       [&](const SceneGroup &g) {
				       return g.id == group_id;
			       });
	if (it == groups_.end()) {
		return false;
	}
	groups_.erase(it);
	dirty_ = true;
	return true;
}

bool SceneGroupsManager::SetGroupActive(const std::string &group_id,
					bool active)
{
	SceneGroup *group = FindGroupMutable(group_id);
	if (!group) {
		return false;
	}
	if (group->active == active) {
		return true;
	}
	group->active = active;
	dirty_ = true;
	// IMPORTANT: Never clear consumed_scene_ids_ when toggling a group!
	return true;
}

bool SceneGroupsManager::SetGroupExpanded(const std::string &group_id,
					  bool expanded)
{
	SceneGroup *group = FindGroupMutable(group_id);
	if (!group) {
		return false;
	}
	if (group->expanded != expanded) {
		group->expanded = expanded;
		dirty_ = true;
	}
	return true;
}

bool SceneGroupsManager::AddSceneToGroup(const std::string &group_id,
					 const std::string &scene_id,
					 const std::string &scene_name)
{
	if (scene_id.empty()) {
		return false;
	}
	SceneGroup *group = FindGroupMutable(group_id);
	if (!group) {
		return false;
	}
	if (!scene_name.empty()) {
		known_scene_names_[scene_id] = scene_name;
	}
	auto it = std::find(group->scene_ids.begin(), group->scene_ids.end(),
			    scene_id);
	if (it != group->scene_ids.end()) {
		return false;
	}
	group->scene_ids.push_back(scene_id);
	dirty_ = true;
	return true;
}

int SceneGroupsManager::AddScenesToGroup(
	const std::string &group_id,
	const std::vector<std::string> &scene_ids)
{
	int added = 0;
	for (const auto &sid : scene_ids) {
		if (AddSceneToGroup(group_id, sid)) {
			++added;
		}
	}
	return added;
}

bool SceneGroupsManager::RemoveSceneFromGroup(const std::string &group_id,
					      const std::string &scene_id)
{
	SceneGroup *group = FindGroupMutable(group_id);
	if (!group) {
		return false;
	}
	auto it = std::find(group->scene_ids.begin(), group->scene_ids.end(),
			    scene_id);
	if (it == group->scene_ids.end()) {
		return false;
	}
	group->scene_ids.erase(it);
	dirty_ = true;
	return true;
}

int SceneGroupsManager::RemoveScenesFromGroup(
	const std::string &group_id,
	const std::vector<std::string> &scene_ids)
{
	int removed = 0;
	for (const auto &sid : scene_ids) {
		if (RemoveSceneFromGroup(group_id, sid)) {
			++removed;
		}
	}
	return removed;
}

const SceneGroup *SceneGroupsManager::FindGroup(
	const std::string &group_id) const
{
	auto it = std::find_if(groups_.begin(), groups_.end(),
			       [&](const SceneGroup &g) {
				       return g.id == group_id;
			       });
	return (it == groups_.end()) ? nullptr : &(*it);
}

SceneGroup *SceneGroupsManager::FindGroupMutable(const std::string &group_id)
{
	auto it = std::find_if(groups_.begin(), groups_.end(),
			       [&](const SceneGroup &g) {
				       return g.id == group_id;
			       });
	return (it == groups_.end()) ? nullptr : &(*it);
}

bool SceneGroupsManager::IsSceneManaged(const std::string &scene_id) const
{
	return TotalGroupCountForScene(scene_id) > 0;
}

bool SceneGroupsManager::IsSceneConsumed(const std::string &scene_id) const
{
	return consumed_scene_ids_.count(scene_id) > 0;
}

bool SceneGroupsManager::IsSceneInAnyActiveGroup(
	const std::string &scene_id) const
{
	return ActiveGroupCountForScene(scene_id) > 0;
}

int SceneGroupsManager::ActiveGroupCountForScene(
	const std::string &scene_id) const
{
	int count = 0;
	for (const auto &g : groups_) {
		if (!g.active) {
			continue;
		}
		if (std::find(g.scene_ids.begin(), g.scene_ids.end(),
			      scene_id) != g.scene_ids.end()) {
			++count;
		}
	}
	return count;
}

int SceneGroupsManager::TotalGroupCountForScene(
	const std::string &scene_id) const
{
	int count = 0;
	for (const auto &g : groups_) {
		if (std::find(g.scene_ids.begin(), g.scene_ids.end(),
			      scene_id) != g.scene_ids.end()) {
			++count;
		}
	}
	return count;
}

bool SceneGroupsManager::SceneExists(const std::string &scene_id) const
{
	return existing_scenes_.count(scene_id) > 0;
}

std::string SceneGroupsManager::ResolveSceneName(
	const std::string &scene_id) const
{
	auto it = existing_scenes_.find(scene_id);
	if (it != existing_scenes_.end() && !it->second.name.empty()) {
		return it->second.name;
	}
	auto kit = known_scene_names_.find(scene_id);
	if (kit != known_scene_names_.end() && !kit->second.empty()) {
		return kit->second;
	}
	return scene_id;
}

bool SceneGroupsManager::ComputeEffectiveVisibility(const std::string &scene_id,
						    bool &out_is_managed) const
{
	const int total_groups = TotalGroupCountForScene(scene_id);
	out_is_managed = (total_groups > 0);
	if (!out_is_managed) {
		auto it = existing_scenes_.find(scene_id);
		return (it != existing_scenes_.end())
			       ? it->second.show_in_multiview
			       : true;
	}

	// Consumption ALWAYS takes precedence over active groups.
	if (IsSceneConsumed(scene_id)) {
		return false;
	}

	// Otherwise visible if and only if at least one containing group is active.
	return IsSceneInAnyActiveGroup(scene_id);
}

SceneViewInfo SceneGroupsManager::BuildSceneViewInfo(
	const std::string &scene_id) const
{
	SceneViewInfo info;
	info.id = scene_id;
	info.name = ResolveSceneName(scene_id);
	info.missing = !SceneExists(scene_id);
	info.consumed = IsSceneConsumed(scene_id);
	info.on_program = (!program_scene_id_.empty() &&
			   scene_id == program_scene_id_);
	info.on_preview = (!preview_scene_id_.empty() &&
			   scene_id == preview_scene_id_);
	info.active_group_count = ActiveGroupCountForScene(scene_id);
	info.total_group_count = TotalGroupCountForScene(scene_id);

	bool is_managed = false;
	info.show_in_multiview =
		ComputeEffectiveVisibility(scene_id, is_managed);

	if (info.missing) {
		info.availability = SceneAvailability::Missing;
	} else if (info.on_program) {
		info.availability = SceneAvailability::OnProgram;
	} else if (info.consumed) {
		info.availability = SceneAvailability::Consumed;
	} else if (!is_managed) {
		info.availability = SceneAvailability::Unmanaged;
	} else if (info.active_group_count > 0) {
		info.availability = SceneAvailability::Available;
	} else {
		info.availability = SceneAvailability::Unavailable;
	}
	return info;
}

std::vector<SceneViewInfo> SceneGroupsManager::BuildGroupSceneViews(
	const std::string &group_id, const std::string &filter_text) const
{
	std::vector<SceneViewInfo> result;
	const SceneGroup *group = FindGroup(group_id);
	if (!group) {
		return result;
	}
	const std::string lower_filter = ToLowerAscii(Trim(filter_text));
	for (const auto &sid : group->scene_ids) {
		SceneViewInfo view = BuildSceneViewInfo(sid);
		if (!lower_filter.empty()) {
			if (ToLowerAscii(view.name).find(lower_filter) ==
			    std::string::npos) {
				continue;
			}
		}
		result.push_back(std::move(view));
	}
	return result;
}

std::vector<SceneDescriptor> SceneGroupsManager::ExistingScenes() const
{
	std::vector<SceneDescriptor> out;
	out.reserve(existing_scene_order_.size());
	for (const auto &sid : existing_scene_order_) {
		auto it = existing_scenes_.find(sid);
		if (it != existing_scenes_.end()) {
			out.push_back(it->second);
		}
	}
	return out;
}

bool SceneGroupsManager::MarkSceneConsumed(const std::string &scene_id,
					   bool only_if_managed)
{
	if (scene_id.empty()) {
		return false;
	}
	// Absolute protection: never consume the scene currently on Program.
	if (!program_scene_id_.empty() && scene_id == program_scene_id_) {
		return false;
	}
	if (only_if_managed && !IsSceneManaged(scene_id)) {
		return false;
	}
	auto inserted = consumed_scene_ids_.insert(scene_id);
	if (inserted.second) {
		dirty_ = true;
		return true;
	}
	return false;
}

size_t SceneGroupsManager::RestoreAllConsumedScenes()
{
	const size_t count = consumed_scene_ids_.size();
	if (count > 0) {
		consumed_scene_ids_.clear();
		dirty_ = true;
	}
	return count;
}

std::vector<std::pair<std::string, bool>>
SceneGroupsManager::BuildDesiredMultiviewStates() const
{
	std::unordered_set<std::string> unique_ids;
	std::vector<std::string> ordered_ids;

	for (const auto &g : groups_) {
		for (const auto &sid : g.scene_ids) {
			if (unique_ids.insert(sid).second) {
				ordered_ids.push_back(sid);
			}
		}
	}
	for (const auto &sid : consumed_scene_ids_) {
		if (unique_ids.insert(sid).second) {
			ordered_ids.push_back(sid);
		}
	}

	std::vector<std::pair<std::string, bool>> desired;
	desired.reserve(ordered_ids.size());
	for (const auto &sid : ordered_ids) {
		bool is_managed = false;
		bool visible = ComputeEffectiveVisibility(sid, is_managed);
		if (is_managed || IsSceneConsumed(sid)) {
			desired.emplace_back(sid, visible);
		}
	}
	return desired;
}

MultiviewSyncReport SceneGroupsManager::ApplyToMultiview(
	MultiviewController &controller,
	MultiviewRefreshMode refresh_mode) const
{
	return controller.ApplyBatch(BuildDesiredMultiviewStates(),
				     program_scene_id_, refresh_mode);
}

} // namespace osgm
