#pragma once

#include <string>

namespace osgm {

enum class SceneAvailability {
	Unmanaged,
	Available,
	Unavailable,
	Consumed,
	OnProgram,
	Missing
};

struct SceneViewInfo {
	std::string id;
	std::string name;
	SceneAvailability availability = SceneAvailability::Unavailable;
	bool consumed = false;
	bool on_program = false;
	bool on_preview = false;
	bool missing = false;
	bool show_in_multiview = true;
	int active_group_count = 0;
	int total_group_count = 0;
};

inline const char *SceneAvailabilityLabel(SceneAvailability status)
{
	switch (status) {
	case SceneAvailability::OnProgram:
		return "NO PROGRAMA";
	case SceneAvailability::Consumed:
		return "Utilizada";
	case SceneAvailability::Available:
		return "Disponível";
	case SceneAvailability::Unavailable:
		return "Indisponível";
	case SceneAvailability::Missing:
		return "Inexistente";
	case SceneAvailability::Unmanaged:
	default:
		return "Não gerenciada";
	}
}

} // namespace osgm
