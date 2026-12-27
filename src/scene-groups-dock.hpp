#pragma once

#include "models/plugin-settings.hpp"
#include "models/scene-state.hpp"
#include "scene-groups-manager.hpp"

#include <QDockWidget>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>
#include <QWidget>

#include <functional>
#include <string>
#include <vector>

namespace osgm {

struct DockCallbacks {
	std::function<GroupOperationResult(const std::string &name)>
		on_create_group;
	std::function<GroupOperationResult(const std::string &group_id,
					   const std::string &new_name)>
		on_rename_group;
	std::function<bool(const std::string &group_id)> on_delete_group;
	std::function<void(const std::string &group_id, bool active)>
		on_set_group_active;
	std::function<void(const std::string &group_id, bool expanded)>
		on_set_group_expanded;
	std::function<void(const std::string &group_id,
			   const std::vector<std::string> &add_ids,
			   const std::vector<std::string> &remove_ids)>
		on_update_group_scenes;
	std::function<void()> on_restore_consumed;
	std::function<void(const PluginSettings &settings)> on_update_settings;
	std::function<void()> on_request_multiview_refresh_help;
};

class SceneGroupsDock : public QDockWidget {
	Q_OBJECT

public:
	explicit SceneGroupsDock(SceneGroupsManager &manager,
				 PluginSettings &settings,
				 DockCallbacks callbacks,
				 QWidget *parent = nullptr);
	~SceneGroupsDock() override = default;

	void RefreshView();
	void ShowWarningBanner(const QString &message);
	void ClearWarningBanner();
	void ShowMultiviewHint(const QString &message);
	void ClearMultiviewHint();

private slots:
	void OnNewGroupClicked();
	void OnRestoreClicked();
	void OnSettingsClicked();
	void OnSearchChanged(const QString &text);

private:
	void BuildUi();
	QWidget *CreateGroupCard(const SceneGroup &group,
				 const std::string &filter_text);
	void OpenManageScenesDialog(const SceneGroup &group);
	void OpenGroupContextMenu(const SceneGroup &group,
				  const QPoint &global_pos);

	SceneGroupsManager &manager_;
	PluginSettings &settings_;
	DockCallbacks callbacks_;

	QLabel *collection_label_ = nullptr;
	QLabel *warning_banner_ = nullptr;
	QLabel *multiview_hint_ = nullptr;
	QLineEdit *search_input_ = nullptr;
	QScrollArea *scroll_area_ = nullptr;
	QWidget *groups_container_ = nullptr;
	QVBoxLayout *groups_layout_ = nullptr;
	QPushButton *restore_btn_ = nullptr;
	QPushButton *settings_btn_ = nullptr;
};

} // namespace osgm
