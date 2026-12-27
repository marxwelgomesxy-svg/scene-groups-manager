#include "test-harness.hpp"

#include "multiview-controller.hpp"
#include "scene-groups-manager.hpp"

#include <unordered_map>

using namespace osgm;

namespace {

class FakeMultiviewBackend : public IMultiviewBackend {
public:
	std::unordered_map<std::string, bool> visibility;
	int set_calls = 0;
	int refresh_calls = 0;
	bool refresh_succeeds = true;

	bool GetShowInMultiview(const std::string &scene_id,
				bool &out_visible) const override
	{
		auto it = visibility.find(scene_id);
		if (it == visibility.end()) {
			return false;
		}
		out_visible = it->second;
		return true;
	}

	bool SetShowInMultiview(const std::string &scene_id,
				bool visible) override
	{
		auto it = visibility.find(scene_id);
		if (it == visibility.end()) {
			return false;
		}
		it->second = visible;
		++set_calls;
		return true;
	}

	bool SceneExists(const std::string &scene_id) const override
	{
		return visibility.count(scene_id) > 0;
	}

	bool TryRefreshNativeMultiview(MultiviewRefreshMode mode) override
	{
		if (mode == MultiviewRefreshMode::ManualNotifyOnly ||
		    mode == MultiviewRefreshMode::SafePrivateSettingsOnly) {
			return false;
		}
		++refresh_calls;
		return refresh_succeeds;
	}
};

} // namespace

OSGM_TEST(Test22_ProgramSceneIsNeverHiddenInMultiview)
{
	FakeMultiviewBackend backend;
	backend.visibility = {{"cam1", true}, {"cam2", true}};
	MultiviewController ctrl(backend);

	SceneGroupsManager mgr;
	mgr.SyncExistingScenes({{"cam1", "Câmera 01", true},
				{"cam2", "Câmera 02", true}});
	auto g = mgr.CreateGroup("CÂMERAS", true);
	mgr.AddScenesToGroup(g.group_id, {"cam1", "cam2"});

	// cam1 is LIVE on Program right now
	mgr.SetProgramScene("cam1");
	// Deactivate the group containing cam1 and cam2
	mgr.SetGroupActive(g.group_id, false);

	auto report = mgr.ApplyToMultiview(
		ctrl, MultiviewRefreshMode::SafeQtWindowRefresh);

	// cam1 MUST remain visible (protected), while cam2 is hidden
	OSGM_EXPECT_TRUE(backend.visibility["cam1"]);
	OSGM_EXPECT_FALSE(backend.visibility["cam2"]);
	OSGM_EXPECT_EQ(report.scenes_protected_program, 1);
	OSGM_EXPECT_EQ(report.scenes_updated, 1);
	OSGM_EXPECT_TRUE(report.native_refresh_triggered);
}

OSGM_TEST(TestMultiviewFallbackHintWhenNativeRefreshUnavailable)
{
	FakeMultiviewBackend backend;
	backend.visibility = {{"sol", true}};
	backend.refresh_succeeds = false;
	MultiviewController ctrl(backend);

	SceneGroupsManager mgr;
	mgr.SyncExistingScenes({{"sol", "Solista", true}});
	auto g = mgr.CreateGroup("LOUVOR", true);
	mgr.AddSceneToGroup(g.group_id, "sol");
	mgr.SetGroupActive(g.group_id, false);

	auto report = mgr.ApplyToMultiview(
		ctrl, MultiviewRefreshMode::SafePrivateSettingsOnly);

	OSGM_EXPECT_FALSE(backend.visibility["sol"]);
	OSGM_EXPECT_FALSE(report.native_refresh_triggered);
	OSGM_EXPECT_TRUE(report.requires_manual_refresh_hint);
}
