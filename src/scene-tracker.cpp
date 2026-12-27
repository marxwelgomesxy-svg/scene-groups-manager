#include "scene-tracker.hpp"

namespace osgm {

void SceneTracker::InitializeBaseline(const std::string &program_scene_id,
				      const std::string &preview_scene_id,
				      bool studio_mode_active)
{
	ready_ = true;
	studio_mode_active_ = studio_mode_active;
	transition_in_progress_ = false;
	current_program_scene_id_ = program_scene_id;
	current_preview_scene_id_ =
		studio_mode_active ? preview_scene_id : std::string();
	pending_from_scene_id_.clear();
}

void SceneTracker::Suspend()
{
	ready_ = false;
	transition_in_progress_ = false;
	pending_from_scene_id_.clear();
}

void SceneTracker::SetStudioMode(bool active)
{
	studio_mode_active_ = active;
	if (!active) {
		current_preview_scene_id_.clear();
	}
}

void SceneTracker::OnPreviewChanged(const std::string &preview_scene_id)
{
	if (!studio_mode_active_) {
		return;
	}
	// Changing Preview NEVER consumes any scene.
	current_preview_scene_id_ = preview_scene_id;
}

void SceneTracker::OnTransitionStarted(
	const std::string &from_program_scene_id)
{
	if (!ready_) {
		return;
	}
	if (!transition_in_progress_) {
		pending_from_scene_id_ =
			!from_program_scene_id.empty()
				? from_program_scene_id
				: current_program_scene_id_;
		transition_in_progress_ = true;
	}
	// Starting a transition NEVER consumes any scene.
}

TrackerEventResult SceneTracker::OnTransitionCompleted(
	const std::string &confirmed_program_scene_id,
	bool auto_consume_enabled)
{
	TrackerEventResult res;
	res.current_program_scene_id = current_program_scene_id_;

	if (!ready_) {
		return res;
	}

	const std::string previous_scene =
		!pending_from_scene_id_.empty() ? pending_from_scene_id_
						: current_program_scene_id_;

	transition_in_progress_ = false;
	pending_from_scene_id_.clear();

	if (confirmed_program_scene_id.empty()) {
		return res;
	}

	// If transition stopped and the confirmed Program scene is STILL the
	// previous scene, the transition was interrupted/aborted/reverted.
	if (confirmed_program_scene_id == previous_scene) {
		res.transition_aborted = true;
		res.previous_program_scene_id = previous_scene;
		res.current_program_scene_id = current_program_scene_id_;
		return res;
	}

	// Confirmed transition to a genuinely different Program scene.
	current_program_scene_id_ = confirmed_program_scene_id;
	res.program_changed = true;
	res.previous_program_scene_id = previous_scene;
	res.current_program_scene_id = current_program_scene_id_;

	if (auto_consume_enabled && !previous_scene.empty() &&
	    previous_scene != current_program_scene_id_) {
		res.scene_to_consume_id = previous_scene;
	}

	return res;
}

void SceneTracker::OnSceneRemoved(const std::string &scene_id)
{
	if (scene_id.empty()) {
		return;
	}
	if (current_preview_scene_id_ == scene_id) {
		current_preview_scene_id_.clear();
	}
	if (pending_from_scene_id_ == scene_id) {
		pending_from_scene_id_.clear();
	}
	if (current_program_scene_id_ == scene_id) {
		current_program_scene_id_.clear();
	}
}

} // namespace osgm
