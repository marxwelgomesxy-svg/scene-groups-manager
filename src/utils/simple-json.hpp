#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace osgm {

class JsonValue {
public:
	enum class Type { Null, Bool, Number, String, Array, Object };

	using Array = std::vector<JsonValue>;
	using Object = std::map<std::string, JsonValue>;

	JsonValue();
	static JsonValue MakeBool(bool v);
	static JsonValue MakeNumber(double v);
	static JsonValue MakeInt(int64_t v);
	static JsonValue MakeString(std::string v);
	static JsonValue MakeArray(Array v = {});
	static JsonValue MakeObject(Object v = {});

	Type type() const { return type_; }
	bool is_null() const { return type_ == Type::Null; }
	bool is_bool() const { return type_ == Type::Bool; }
	bool is_number() const { return type_ == Type::Number; }
	bool is_string() const { return type_ == Type::String; }
	bool is_array() const { return type_ == Type::Array; }
	bool is_object() const { return type_ == Type::Object; }

	bool as_bool(bool fallback = false) const;
	double as_number(double fallback = 0.0) const;
	int64_t as_int(int64_t fallback = 0) const;
	const std::string &as_string() const;
	const Array &as_array() const;
	const Object &as_object() const;
	Array &mutable_array();
	Object &mutable_object();

	const JsonValue *get(const std::string &key) const;
	bool has(const std::string &key) const;
	void set(const std::string &key, JsonValue value);
	void push(JsonValue value);

	std::string Dump(int indent = 2) const;
	static bool Parse(const std::string &text, JsonValue &out,
			  std::string &error_out);

private:
	Type type_ = Type::Null;
	bool bool_val_ = false;
	double num_val_ = 0.0;
	std::string str_val_;
	Array arr_val_;
	Object obj_val_;
};

} // namespace osgm
