#include "multiview-controller.hpp"

namespace osgm {

MultiviewController::MultiviewController(IMultiviewBackend &backend)
	: backend_(backend)
{
}

bool MultiviewController::ApplySceneVisibility(
	const std::string &scene_id, bool desired_visible,
	const std::string &current_program_scene_id, bool &out_was_protected,
	bool &out_changed)
{
	out_was_protected = false;
	out_changed = false;

	if (scene_id.empty()) {
		return false;
	}

	if (!backend_.SceneExists(scene_id)) {
		return false;
	}

	// Absolute live-broadcast protection rule:
	// Never hide the scene currently airing on Program.
	if (!desired_visible && !current_program_scene_id.empty() &&
	    scene_id == current_program_scene_id) {
		out_was_protected = true;
		return true;
	}

	bool current_visible = true;
	if (backend_.GetShowInMultiview(scene_id, current_visible) &&
	    current_visible == desired_visible) {
		return true;
	}

	if (!backend_.SetShowInMultiview(scene_id, desired_visible)) {
		return false;
	}

	out_changed = true;
	return true;
}

MultiviewSyncReport MultiviewController::ApplyBatch(
	const std::vector<std::pair<std::string, bool>> &desired_states,
	const std::string &current_program_scene_id,
	MultiviewRefreshMode refresh_mode)
{
	MultiviewSyncReport report;

	for (const auto &entry : desired_states) {
		++report.scenes_evaluated;
		const std::string &scene_id = entry.first;
		const bool desired_visible = entry.second;

		if (!backend_.SceneExists(scene_id)) {
			++report.scenes_missing;
			continue;
		}

		bool was_protected = false;
		bool changed = false;
		if (ApplySceneVisibility(scene_id, desired_visible,
					 current_program_scene_id,
					 was_protected, changed)) {
			if (was_protected) {
				++report.scenes_protected_program;
			}
			if (changed) {
				++report.scenes_updated;
			}
		}
	}

	if (report.scenes_updated > 0) {
		report.native_refresh_triggered =
			backend_.TryRefreshNativeMultiview(refresh_mode);
		last_refresh_confirmed_ = report.native_refresh_triggered;

		if (!report.native_refresh_triggered) {
			report.requires_manual_refresh_hint = true;
			report.message =
				"show_in_multiview atualizado. No OBS 27.2.4, "
				"reabra ou atualize o projetor Multiview se a "
				"grade já estiver aberta e não refletir a "
				"mudança automaticamente.";
		} else {
			report.message =
				"Múltipla Tela nativa atualizada.";
		}
	} else {
		report.native_refresh_triggered = last_refresh_confirmed_;
		report.requires_manual_refresh_hint = false;
	}

	return report;
}

} // namespace osgm
