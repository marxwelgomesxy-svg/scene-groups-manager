#include "scene-groups-dock.hpp"

#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QFrame>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QListWidget>
#include <QMenu>
#include <QMessageBox>
#include <QSignalBlocker>
#include <QToolButton>

#include <algorithm>
#include <unordered_set>

namespace osgm {

namespace {

QString SceneStatusStyle(SceneAvailability avail)
{
	switch (avail) {
	case SceneAvailability::OnProgram:
		return QStringLiteral(
			"color: #ffd166; font-weight: bold; "
			"background-color: #4a3800; padding: 1px 5px; "
			"border-radius: 3px;");
	case SceneAvailability::Available:
		return QStringLiteral("color: #6cb4ff; font-weight: 600;");
	case SceneAvailability::Consumed:
		return QStringLiteral("color: #ff8a5b; font-weight: 600;");
	case SceneAvailability::Missing:
		return QStringLiteral("color: #ff5c77; font-weight: 600;");
	case SceneAvailability::Unavailable:
	case SceneAvailability::Unmanaged:
	default:
		return QStringLiteral("color: #9aa0a6;");
	}
}

class ManageScenesDialog : public QDialog {
public:
	ManageScenesDialog(const QString &group_name,
			   const std::vector<SceneDescriptor> &all_scenes,
			   const std::vector<std::string> &current_ids,
			   QWidget *parent = nullptr)
		: QDialog(parent)
	{
		setWindowTitle(
			QStringLiteral("Gerenciar Cenas — %1").arg(group_name));
		resize(380, 460);

		auto *layout = new QVBoxLayout(this);

		auto *info = new QLabel(
			QStringLiteral(
				"Selecione as cenas vinculadas a este grupo. "
				"As cenas originais do OBS nunca são copiadas ou modificadas."),
			this);
		info->setWordWrap(true);
		layout->addWidget(info);

		filter_edit_ = new QLineEdit(this);
		filter_edit_->setPlaceholderText(
			QStringLiteral("Pesquisar cenas..."));
		layout->addWidget(filter_edit_);

		auto *btn_row = new QHBoxLayout();
		auto *select_all_btn =
			new QPushButton(QStringLiteral("Selecionar Visíveis"), this);
		auto *clear_all_btn =
			new QPushButton(QStringLiteral("Desmarcar Visíveis"), this);
		btn_row->addWidget(select_all_btn);
		btn_row->addWidget(clear_all_btn);
		layout->addLayout(btn_row);

		list_widget_ = new QListWidget(this);
		list_widget_->setSelectionMode(QAbstractItemView::NoSelection);

		std::unordered_set<std::string> initial_set(current_ids.begin(),
							    current_ids.end());

		for (const auto &scene : all_scenes) {
			auto *item = new QListWidgetItem(
				QString::fromUtf8(scene.name.c_str()),
				list_widget_);
			item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
			const bool checked = initial_set.count(scene.id) > 0;
			item->setCheckState(checked ? Qt::Checked
						    : Qt::Unchecked);
			item->setData(Qt::UserRole,
				      QString::fromUtf8(scene.id.c_str()));
			original_ids_.insert(scene.id);
		}

		// Keep missing scenes visible so user can explicitly remove them
		for (const auto &sid : current_ids) {
			bool exists = false;
			for (const auto &scene : all_scenes) {
				if (scene.id == sid) {
					exists = true;
					break;
				}
			}
			if (!exists) {
				auto *item = new QListWidgetItem(
					QStringLiteral("[Inexistente] %1")
						.arg(QString::fromUtf8(
							sid.c_str())),
					list_widget_);
				item->setFlags(item->flags() |
					       Qt::ItemIsUserCheckable);
				item->setCheckState(Qt::Checked);
				item->setData(Qt::UserRole,
					      QString::fromUtf8(sid.c_str()));
				original_ids_.insert(sid);
			}
		}

		layout->addWidget(list_widget_, 1);

		auto *buttons = new QDialogButtonBox(
			QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
		layout->addWidget(buttons);

		connect(filter_edit_, &QLineEdit::textChanged, this,
			[this](const QString &q) {
				const QString needle = q.trimmed().toLower();
				for (int i = 0; i < list_widget_->count();
				     ++i) {
					QListWidgetItem *item =
						list_widget_->item(i);
					const bool match =
						needle.isEmpty() ||
						item->text()
							.toLower()
							.contains(needle);
					item->setHidden(!match);
				}
			});

		connect(select_all_btn, &QPushButton::clicked, this, [this]() {
			for (int i = 0; i < list_widget_->count(); ++i) {
				QListWidgetItem *item = list_widget_->item(i);
				if (!item->isHidden()) {
					item->setCheckState(Qt::Checked);
				}
			}
		});

		connect(clear_all_btn, &QPushButton::clicked, this, [this]() {
			for (int i = 0; i < list_widget_->count(); ++i) {
				QListWidgetItem *item = list_widget_->item(i);
				if (!item->isHidden()) {
					item->setCheckState(Qt::Unchecked);
				}
			}
		});

		connect(buttons, &QDialogButtonBox::accepted, this,
			&QDialog::accept);
		connect(buttons, &QDialogButtonBox::rejected, this,
			&QDialog::reject);
	}

	std::vector<std::string> SelectedIds() const
	{
		std::vector<std::string> out;
		for (int i = 0; i < list_widget_->count(); ++i) {
			QListWidgetItem *item = list_widget_->item(i);
			if (item->checkState() == Qt::Checked) {
				out.push_back(
					item->data(Qt::UserRole)
						.toString()
						.toStdString());
			}
		}
		return out;
	}

private:
	QLineEdit *filter_edit_ = nullptr;
	QListWidget *list_widget_ = nullptr;
	std::unordered_set<std::string> original_ids_;
};

class SettingsDialog : public QDialog {
public:
	SettingsDialog(const PluginSettings &current, QWidget *parent = nullptr)
		: QDialog(parent)
	{
		setWindowTitle(QStringLiteral(
			"Configurações — OBS Scene Groups Manager"));
		resize(430, 320);

		auto *layout = new QVBoxLayout(this);
		auto *form = new QFormLayout();

		auto_consume_cb_ = new QCheckBox(
			QStringLiteral(
				"Consumir cena automaticamente ao sair do Programa"),
			this);
		auto_consume_cb_->setChecked(
			current.auto_consume_on_program_exit);
		form->addRow(auto_consume_cb_);

		only_managed_cb_ = new QCheckBox(
			QStringLiteral(
				"Consumir somente cenas vinculadas a grupos"),
			this);
		only_managed_cb_->setChecked(
			current.consume_only_managed_scenes);
		form->addRow(only_managed_cb_);

		confirm_restore_cb_ = new QCheckBox(
			QStringLiteral(
				"Pedir confirmação antes de restaurar cenas utilizadas"),
			this);
		confirm_restore_cb_->setChecked(current.confirm_before_restore);
		form->addRow(confirm_restore_cb_);

		confirm_delete_cb_ = new QCheckBox(
			QStringLiteral(
				"Pedir confirmação antes de excluir grupo"),
			this);
		confirm_delete_cb_->setChecked(
			current.confirm_before_delete_group);
		form->addRow(confirm_delete_cb_);

		refresh_combo_ = new QComboBox(this);
		refresh_combo_->addItem(
			QStringLiteral(
				"Tentativa Qt segura + show_in_multiview (recomendado)"),
			static_cast<int>(
				MultiviewRefreshMode::SafeQtWindowRefresh));
		refresh_combo_->addItem(
			QStringLiteral("Somente show_in_multiview (API pura)"),
			static_cast<int>(
				MultiviewRefreshMode::SafePrivateSettingsOnly));
		refresh_combo_->addItem(
			QStringLiteral("Somente aviso manual"),
			static_cast<int>(
				MultiviewRefreshMode::ManualNotifyOnly));
		const int idx = refresh_combo_->findData(
			static_cast<int>(current.refresh_mode));
		refresh_combo_->setCurrentIndex(idx >= 0 ? idx : 0);
		form->addRow(QStringLiteral("Atualização do Multiview:"),
			     refresh_combo_);

		layout->addLayout(form);

		auto *note = new QLabel(
			QStringLiteral(
				"Compatibilidade OBS 27.2.4: a API pública não "
				"expõe um comando oficial para reconstruir a "
				"janela Multiview aberta. O plugin atualiza "
				"imediatamente a propriedade nativa "
				"'show_in_multiview' e nunca interfere na "
				"transmissão ao vivo."),
			this);
		note->setWordWrap(true);
		note->setStyleSheet(QStringLiteral(
			"color: #b0b8c1; font-size: 11px; padding: 6px; "
			"border: 1px solid #3c434d; border-radius: 4px;"));
		layout->addWidget(note);

		auto *buttons = new QDialogButtonBox(
			QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
		layout->addWidget(buttons);
		connect(buttons, &QDialogButtonBox::accepted, this,
			&QDialog::accept);
		connect(buttons, &QDialogButtonBox::rejected, this,
			&QDialog::reject);
	}

	PluginSettings GetSettings(const PluginSettings &base) const
	{
		PluginSettings out = base;
		out.auto_consume_on_program_exit =
			auto_consume_cb_->isChecked();
		out.consume_only_managed_scenes = only_managed_cb_->isChecked();
		out.confirm_before_restore = confirm_restore_cb_->isChecked();
		out.confirm_before_delete_group = confirm_delete_cb_->isChecked();
		out.refresh_mode = static_cast<MultiviewRefreshMode>(
			refresh_combo_->currentData().toInt());
		return out;
	}

private:
	QCheckBox *auto_consume_cb_ = nullptr;
	QCheckBox *only_managed_cb_ = nullptr;
	QCheckBox *confirm_restore_cb_ = nullptr;
	QCheckBox *confirm_delete_cb_ = nullptr;
	QComboBox *refresh_combo_ = nullptr;
};

} // namespace

SceneGroupsDock::SceneGroupsDock(SceneGroupsManager &manager,
				 PluginSettings &settings,
				 DockCallbacks callbacks, QWidget *parent)
	: QDockWidget(QStringLiteral("SCENE GROUPS MANAGER"), parent),
	  manager_(manager),
	  settings_(settings),
	  callbacks_(std::move(callbacks))
{
	setObjectName(QStringLiteral("OBSSceneGroupsManagerDock"));
	setAllowedAreas(Qt::AllDockWidgetAreas);
	setFeatures(QDockWidget::DockWidgetClosable |
		    QDockWidget::DockWidgetMovable |
		    QDockWidget::DockWidgetFloatable);
	BuildUi();
	RefreshView();
}

void SceneGroupsDock::BuildUi()
{
	auto *root = new QWidget(this);
	auto *main_layout = new QVBoxLayout(root);
	main_layout->setContentsMargins(8, 8, 8, 8);
	main_layout->setSpacing(6);

	auto *title = new QLabel(QStringLiteral("SCENE GROUPS MANAGER"), root);
	title->setStyleSheet(QStringLiteral(
		"font-weight: bold; font-size: 13px; letter-spacing: 0.5px;"));
	main_layout->addWidget(title);

	collection_label_ = new QLabel(root);
	collection_label_->setStyleSheet(
		QStringLiteral("color: #9aa0a6; font-size: 11px;"));
	main_layout->addWidget(collection_label_);

	warning_banner_ = new QLabel(root);
	warning_banner_->setWordWrap(true);
	warning_banner_->setVisible(false);
	warning_banner_->setStyleSheet(QStringLiteral(
		"background-color: #4b2d18; color: #ffd7ba; "
		"border: 1px solid #d47b3a; border-radius: 3px; padding: 5px; "
		"font-size: 11px;"));
	main_layout->addWidget(warning_banner_);

	multiview_hint_ = new QLabel(root);
	multiview_hint_->setWordWrap(true);
	multiview_hint_->setVisible(false);
	multiview_hint_->setStyleSheet(QStringLiteral(
		"background-color: #1c2f45; color: #cde3ff; "
		"border: 1px solid #3f6ea6; border-radius: 3px; padding: 5px; "
		"font-size: 11px;"));
	main_layout->addWidget(multiview_hint_);

	auto *new_group_btn =
		new QPushButton(QStringLiteral("+ NOVO GRUPO"), root);
	new_group_btn->setStyleSheet(QStringLiteral(
		"font-weight: bold; padding: 5px 8px;"));
	connect(new_group_btn, &QPushButton::clicked, this,
		&SceneGroupsDock::OnNewGroupClicked);
	main_layout->addWidget(new_group_btn);

	search_input_ = new QLineEdit(root);
	search_input_->setPlaceholderText(QStringLiteral("Pesquisar cenas..."));
	search_input_->setClearButtonEnabled(true);
	connect(search_input_, &QLineEdit::textChanged, this,
		&SceneGroupsDock::OnSearchChanged);
	main_layout->addWidget(search_input_);

	scroll_area_ = new QScrollArea(root);
	scroll_area_->setWidgetResizable(true);
	scroll_area_->setFrameShape(QFrame::NoFrame);

	groups_container_ = new QWidget(scroll_area_);
	groups_layout_ = new QVBoxLayout(groups_container_);
	groups_layout_->setContentsMargins(0, 0, 0, 0);
	groups_layout_->setSpacing(8);
	scroll_area_->setWidget(groups_container_);
	main_layout->addWidget(scroll_area_, 1);

	restore_btn_ = new QPushButton(
		QStringLiteral("RESTAURAR CENAS UTILIZADAS"), root);
	restore_btn_->setStyleSheet(QStringLiteral(
		"font-weight: bold; padding: 6px 8px;"));
	connect(restore_btn_, &QPushButton::clicked, this,
		&SceneGroupsDock::OnRestoreClicked);
	main_layout->addWidget(restore_btn_);

	settings_btn_ = new QPushButton(QStringLiteral("CONFIGURAÇÕES"), root);
	connect(settings_btn_, &QPushButton::clicked, this,
		&SceneGroupsDock::OnSettingsClicked);
	main_layout->addWidget(settings_btn_);

	setWidget(root);
}

void SceneGroupsDock::ShowWarningBanner(const QString &message)
{
	warning_banner_->setText(message);
	warning_banner_->setVisible(!message.trimmed().isEmpty());
}

void SceneGroupsDock::ClearWarningBanner()
{
	warning_banner_->clear();
	warning_banner_->setVisible(false);
}

void SceneGroupsDock::ShowMultiviewHint(const QString &message)
{
	multiview_hint_->setText(message);
	multiview_hint_->setVisible(!message.trimmed().isEmpty());
}

void SceneGroupsDock::ClearMultiviewHint()
{
	multiview_hint_->clear();
	multiview_hint_->setVisible(false);
}

void SceneGroupsDock::RefreshView()
{
	collection_label_->setText(
		QStringLiteral("Coleção: %1")
			.arg(QString::fromUtf8(
				manager_.collection_name().c_str())));

	const size_t consumed = manager_.ConsumedCount();
	restore_btn_->setText(
		consumed > 0
			? QStringLiteral("RESTAURAR CENAS UTILIZADAS (%1)")
				  .arg(consumed)
			: QStringLiteral("RESTAURAR CENAS UTILIZADAS"));

	while (QLayoutItem *item = groups_layout_->takeAt(0)) {
		if (QWidget *w = item->widget()) {
			w->deleteLater();
		}
		delete item;
	}

	const std::string filter =
		search_input_ ? search_input_->text().toStdString()
			      : std::string();

	const auto &groups = manager_.groups();
	if (groups.empty()) {
		auto *empty_lbl = new QLabel(
			QStringLiteral(
				"Nenhum grupo criado ainda.\n"
				"Clique em '+ NOVO GRUPO' para organizar suas cenas."),
			groups_container_);
		empty_lbl->setWordWrap(true);
		empty_lbl->setStyleSheet(QStringLiteral(
			"color: #9aa0a6; padding: 12px; text-align: center;"));
		groups_layout_->addWidget(empty_lbl);
	} else {
		for (const auto &g : groups) {
			groups_layout_->addWidget(CreateGroupCard(g, filter));
		}
	}

	groups_layout_->addStretch(1);
}

QWidget *SceneGroupsDock::CreateGroupCard(const SceneGroup &group,
					  const std::string &filter_text)
{
	auto *card = new QFrame(groups_container_);
	card->setFrameShape(QFrame::StyledPanel);
	card->setStyleSheet(
		group.active
			? QStringLiteral(
				  "QFrame { border: 1px solid #2e8b57; "
				  "border-radius: 4px; padding: 4px; }")
			: QStringLiteral(
				  "QFrame { border: 1px solid #4a4f57; "
				  "border-radius: 4px; padding: 4px; }"));

	auto *card_layout = new QVBoxLayout(card);
	card_layout->setContentsMargins(6, 6, 6, 6);
	card_layout->setSpacing(4);

	auto *header = new QHBoxLayout();
	header->setSpacing(4);

	auto *expand_btn = new QToolButton(card);
	expand_btn->setText(group.expanded ? QStringLiteral("▾")
					   : QStringLiteral("▸"));
	expand_btn->setAutoRaise(true);
	const std::string group_id = group.id;
	connect(expand_btn, &QToolButton::clicked, this,
		[this, group_id, cur_expanded = group.expanded]() {
			if (callbacks_.on_set_group_expanded) {
				callbacks_.on_set_group_expanded(
					group_id, !cur_expanded);
			}
		});
	header->addWidget(expand_btn);

	auto *name_lbl =
		new QLabel(QString::fromUtf8(group.name.c_str()), card);
	name_lbl->setStyleSheet(
		QStringLiteral("font-weight: bold; font-size: 12px; border: none;"));
	header->addWidget(name_lbl, 1);

	auto *menu_btn = new QToolButton(card);
	menu_btn->setText(QStringLiteral("⋮"));
	menu_btn->setAutoRaise(true);
	connect(menu_btn, &QToolButton::clicked, this,
		[this, group, menu_btn]() {
			OpenGroupContextMenu(
				group,
				menu_btn->mapToGlobal(QPoint(0, menu_btn->height())));
		});
	header->addWidget(menu_btn);

	card_layout->addLayout(header);

	auto *state_row = new QHBoxLayout();
	auto *state_lbl = new QLabel(
		group.active ? QStringLiteral("● Estado: ATIVO")
			     : QStringLiteral("● Estado: INATIVO"),
		card);
	state_lbl->setStyleSheet(
		group.active
			? QStringLiteral(
				  "color: #4ade80; font-weight: bold; "
				  "font-size: 11px; border: none;")
			: QStringLiteral(
				  "color: #9aa0a6; font-weight: bold; "
				  "font-size: 11px; border: none;"));
	state_row->addWidget(state_lbl, 1);

	auto *toggle_btn = new QPushButton(
		group.active ? QStringLiteral("DESATIVAR")
			     : QStringLiteral("ATIVAR"),
		card);
	toggle_btn->setMinimumWidth(86);
	connect(toggle_btn, &QPushButton::clicked, this,
		[this, group_id, next_state = !group.active]() {
			if (callbacks_.on_set_group_active) {
				callbacks_.on_set_group_active(group_id,
							       next_state);
			}
		});
	state_row->addWidget(toggle_btn);
	card_layout->addLayout(state_row);

	card->setContextMenuPolicy(Qt::CustomContextMenu);
	connect(card, &QWidget::customContextMenuRequested, this,
		[this, group, card](const QPoint &pos) {
			OpenGroupContextMenu(group, card->mapToGlobal(pos));
		});

	if (group.expanded) {
		const auto views =
			manager_.BuildGroupSceneViews(group.id, filter_text);
		if (views.empty()) {
			auto *empty_lbl = new QLabel(
				filter_text.empty()
					? QStringLiteral(
						  "Nenhuma cena vinculada.")
					: QStringLiteral(
						  "Nenhuma cena corresponde à pesquisa."),
				card);
			empty_lbl->setStyleSheet(QStringLiteral(
				"color: #888; font-style: italic; "
				"font-size: 11px; border: none; padding-left: 14px;"));
			card_layout->addWidget(empty_lbl);
		} else {
			for (const auto &sv : views) {
				auto *row = new QHBoxLayout();
				row->setContentsMargins(14, 0, 2, 0);

				QString label_text = QStringLiteral("• %1 — %2")
							     .arg(QString::fromUtf8(
									  sv.name.c_str()),
								  QString::fromUtf8(
									  SceneAvailabilityLabel(
										  sv.availability)));
				if (sv.on_preview && !sv.on_program) {
					label_text +=
						QStringLiteral(" [Preview]");
				}
				auto *s_lbl = new QLabel(label_text, card);
				s_lbl->setWordWrap(true);
				s_lbl->setStyleSheet(
					QStringLiteral("font-size: 11px; border: none; ") +
					SceneStatusStyle(sv.availability));
				row->addWidget(s_lbl, 1);
				card_layout->addLayout(row);
			}
		}

		auto *manage_btn =
			new QPushButton(QStringLiteral("Gerenciar Cenas"), card);
		connect(manage_btn, &QPushButton::clicked, this,
			[this, group]() { OpenManageScenesDialog(group); });
		card_layout->addWidget(manage_btn);
	}

	return card;
}

void SceneGroupsDock::OpenManageScenesDialog(const SceneGroup &group)
{
	ManageScenesDialog dlg(QString::fromUtf8(group.name.c_str()),
			       manager_.ExistingScenes(), group.scene_ids, this);
	if (dlg.exec() != QDialog::Accepted) {
		return;
	}

	const std::vector<std::string> selected = dlg.SelectedIds();
	std::unordered_set<std::string> old_set(group.scene_ids.begin(),
						group.scene_ids.end());
	std::unordered_set<std::string> new_set(selected.begin(),
						selected.end());

	std::vector<std::string> to_add;
	std::vector<std::string> to_remove;
	for (const auto &sid : selected) {
		if (old_set.count(sid) == 0) {
			to_add.push_back(sid);
		}
	}
	for (const auto &sid : group.scene_ids) {
		if (new_set.count(sid) == 0) {
			to_remove.push_back(sid);
		}
	}

	if ((!to_add.empty() || !to_remove.empty()) &&
	    callbacks_.on_update_group_scenes) {
		callbacks_.on_update_group_scenes(group.id, to_add, to_remove);
	}
}

void SceneGroupsDock::OpenGroupContextMenu(const SceneGroup &group,
					   const QPoint &global_pos)
{
	QMenu menu(this);
	QAction *manage_act =
		menu.addAction(QStringLiteral("Gerenciar cenas..."));
	QAction *rename_act = menu.addAction(QStringLiteral("Renomear grupo..."));
	QAction *toggle_act = menu.addAction(
		group.active ? QStringLiteral("Desativar grupo")
			     : QStringLiteral("Ativar grupo"));
	menu.addSeparator();
	QAction *delete_act = menu.addAction(QStringLiteral("Excluir grupo"));

	QAction *chosen = menu.exec(global_pos);
	if (!chosen) {
		return;
	}
	if (chosen == manage_act) {
		OpenManageScenesDialog(group);
	} else if (chosen == rename_act) {
		bool ok = false;
		QString next_name = QInputDialog::getText(
			this, QStringLiteral("Renomear Grupo"),
			QStringLiteral("Novo nome:"), QLineEdit::Normal,
			QString::fromUtf8(group.name.c_str()), &ok);
		if (ok && callbacks_.on_rename_group) {
			const auto res = callbacks_.on_rename_group(
				group.id, next_name.toStdString());
			if (!res.ok) {
				QMessageBox::warning(
					this, QStringLiteral("Erro"),
					QString::fromUtf8(res.error.c_str()));
			}
		}
	} else if (chosen == toggle_act) {
		if (callbacks_.on_set_group_active) {
			callbacks_.on_set_group_active(group.id, !group.active);
		}
	} else if (chosen == delete_act) {
		if (settings_.confirm_before_delete_group) {
			const auto reply = QMessageBox::question(
				this, QStringLiteral("Excluir Grupo"),
				QStringLiteral(
					"Deseja excluir o grupo '%1'?\n"
					"Nenhuma cena do OBS será excluída.")
					.arg(QString::fromUtf8(
						group.name.c_str())),
				QMessageBox::Yes | QMessageBox::No,
				QMessageBox::No);
			if (reply != QMessageBox::Yes) {
				return;
			}
		}
		if (callbacks_.on_delete_group) {
			callbacks_.on_delete_group(group.id);
		}
	}
}

void SceneGroupsDock::OnNewGroupClicked()
{
	bool ok = false;
	QString name = QInputDialog::getText(
		this, QStringLiteral("Novo Grupo de Cenas"),
		QStringLiteral("Nome do grupo:"), QLineEdit::Normal,
		QString(), &ok);
	if (!ok || !callbacks_.on_create_group) {
		return;
	}
	const auto res = callbacks_.on_create_group(name.toStdString());
	if (!res.ok) {
		QMessageBox::warning(this, QStringLiteral("Erro ao criar grupo"),
				     QString::fromUtf8(res.error.c_str()));
	}
}

void SceneGroupsDock::OnRestoreClicked()
{
	const size_t consumed = manager_.ConsumedCount();
	if (consumed == 0) {
		QMessageBox::information(
			this, QStringLiteral("Restaurar Cenas"),
			QStringLiteral(
				"Não há cenas utilizadas para restaurar neste ciclo."));
		return;
	}

	if (settings_.confirm_before_restore) {
		const auto reply = QMessageBox::question(
			this, QStringLiteral("Restaurar Cenas Utilizadas"),
			QStringLiteral(
				"Restaurar %1 cena(s) utilizada(s)?\n\n"
				"As cenas voltarão a ficar disponíveis conforme os grupos ativos. "
				"O Programa e o Preview não serão alterados.")
				.arg(consumed),
			QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
		if (reply != QMessageBox::Yes) {
			return;
		}
	}

	if (callbacks_.on_restore_consumed) {
		callbacks_.on_restore_consumed();
	}
}

void SceneGroupsDock::OnSettingsClicked()
{
	SettingsDialog dlg(settings_, this);
	if (dlg.exec() == QDialog::Accepted && callbacks_.on_update_settings) {
		callbacks_.on_update_settings(dlg.GetSettings(settings_));
	}
}

void SceneGroupsDock::OnSearchChanged(const QString &)
{
	RefreshView();
}

} // namespace osgm
