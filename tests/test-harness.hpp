#pragma once

#include <functional>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace osgm_test {

struct TestCase {
	std::string name;
	std::function<void()> fn;
};

inline std::vector<TestCase> &Registry()
{
	static std::vector<TestCase> cases;
	return cases;
}

inline int Register(const std::string &name, std::function<void()> fn)
{
	Registry().push_back({name, std::move(fn)});
	return 0;
}

inline void Fail(const char *file, int line, const std::string &msg)
{
	std::ostringstream oss;
	oss << file << ":" << line << ": " << msg;
	throw std::runtime_error(oss.str());
}

} // namespace osgm_test

#define OSGM_TEST(TestName)                                                   \
	static void TestName();                                               \
	static int TestName##_reg =                                           \
		::osgm_test::Register(#TestName, &TestName);                  \
	static void TestName()

#define OSGM_EXPECT_TRUE(cond)                                                \
	do {                                                                  \
		if (!(cond)) {                                                \
			::osgm_test::Fail(__FILE__, __LINE__,                 \
					  "Expected true: " #cond);           \
		}                                                             \
	} while (0)

#define OSGM_EXPECT_FALSE(cond)                                               \
	do {                                                                  \
		if ((cond)) {                                                 \
			::osgm_test::Fail(__FILE__, __LINE__,                 \
					  "Expected false: " #cond);          \
		}                                                             \
	} while (0)

#define OSGM_EXPECT_EQ(a, b)                                                  \
	do {                                                                  \
		auto _a = (a);                                                \
		auto _b = (b);                                                \
		if (!(_a == _b)) {                                            \
			std::ostringstream _oss;                              \
			_oss << "Expected " #a " == " #b " (got '" << _a      \
			     << "' vs '" << _b << "')";                       \
			::osgm_test::Fail(__FILE__, __LINE__, _oss.str());    \
		}                                                             \
	} while (0)
