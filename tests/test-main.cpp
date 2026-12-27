#include "test-harness.hpp"

#include <exception>
#include <iostream>

int main()
{
	const auto &cases = osgm_test::Registry();
	int passed = 0;
	int failed = 0;

	std::cout << "Running " << cases.size()
		  << " OBS Scene Groups Manager unit tests...\n";

	for (const auto &tc : cases) {
		try {
			tc.fn();
			++passed;
			std::cout << "[PASS] " << tc.name << "\n";
		} catch (const std::exception &ex) {
			++failed;
			std::cout << "[FAIL] " << tc.name << " -> " << ex.what()
				  << "\n";
		}
	}

	std::cout << "Summary: " << passed << " passed, " << failed
		  << " failed.\n";
	return (failed == 0) ? 0 : 1;
}
