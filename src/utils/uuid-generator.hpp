#pragma once

#include <array>
#include <cstdint>
#include <iomanip>
#include <random>
#include <sstream>
#include <string>

namespace osgm {

inline std::string GenerateUuidV4()
{
	std::random_device rd;
	std::mt19937_64 gen(
		(static_cast<uint64_t>(rd()) << 32) ^
		static_cast<uint64_t>(rd()));
	std::array<uint8_t, 16> bytes{};
	for (size_t i = 0; i < bytes.size(); i += 8) {
		uint64_t v = gen();
		for (size_t j = 0; j < 8; ++j) {
			bytes[i + j] = static_cast<uint8_t>((v >> (j * 8)) & 0xFF);
		}
	}

	// RFC 4122 version 4 and variant 1
	bytes[6] = static_cast<uint8_t>((bytes[6] & 0x0F) | 0x40);
	bytes[8] = static_cast<uint8_t>((bytes[8] & 0x3F) | 0x80);

	std::ostringstream oss;
	oss << std::hex << std::setfill('0');
	for (size_t i = 0; i < bytes.size(); ++i) {
		if (i == 4 || i == 6 || i == 8 || i == 10) {
			oss << '-';
		}
		oss << std::setw(2) << static_cast<int>(bytes[i]);
	}
	return oss.str();
}

} // namespace osgm
