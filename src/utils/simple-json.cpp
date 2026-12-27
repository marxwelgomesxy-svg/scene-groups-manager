#include "simple-json.hpp"

#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <sstream>

namespace osgm {

namespace {

const std::string kEmptyString;
const JsonValue::Array kEmptyArray;
const JsonValue::Object kEmptyObject;

void AppendEscapedString(std::string &out, const std::string &s)
{
	out.push_back('"');
	for (unsigned char c : s) {
		switch (c) {
		case '"':
			out += "\\\"";
			break;
		case '\\':
			out += "\\\\";
			break;
		case '\b':
			out += "\\b";
			break;
		case '\f':
			out += "\\f";
			break;
		case '\n':
			out += "\\n";
			break;
		case '\r':
			out += "\\r";
			break;
		case '\t':
			out += "\\t";
			break;
		default:
			if (c < 0x20) {
				char buf[8];
				std::snprintf(buf, sizeof(buf), "\\u%04x", c);
				out += buf;
			} else {
				out.push_back(static_cast<char>(c));
			}
			break;
		}
	}
	out.push_back('"');
}

void DumpValue(std::string &out, const JsonValue &v, int indent, int depth)
{
	switch (v.type()) {
	case JsonValue::Type::Null:
		out += "null";
		break;
	case JsonValue::Type::Bool:
		out += v.as_bool() ? "true" : "false";
		break;
	case JsonValue::Type::Number: {
		double d = v.as_number();
		if (std::isfinite(d) && std::floor(d) == d &&
		    d >= -9007199254740992.0 && d <= 9007199254740992.0) {
			out += std::to_string(static_cast<int64_t>(d));
		} else if (!std::isfinite(d)) {
			out += "null";
		} else {
			std::ostringstream oss;
			oss.precision(15);
			oss << d;
			out += oss.str();
		}
		break;
	}
	case JsonValue::Type::String:
		AppendEscapedString(out, v.as_string());
		break;
	case JsonValue::Type::Array: {
		const auto &arr = v.as_array();
		if (arr.empty()) {
			out += "[]";
			break;
		}
		out.push_back('[');
		for (size_t i = 0; i < arr.size(); ++i) {
			if (indent > 0) {
				out.push_back('\n');
				out.append(static_cast<size_t>((depth + 1) *
							       indent),
					   ' ');
			}
			DumpValue(out, arr[i], indent, depth + 1);
			if (i + 1 < arr.size()) {
				out.push_back(',');
			}
		}
		if (indent > 0) {
			out.push_back('\n');
			out.append(static_cast<size_t>(depth * indent), ' ');
		}
		out.push_back(']');
		break;
	}
	case JsonValue::Type::Object: {
		const auto &obj = v.as_object();
		if (obj.empty()) {
			out += "{}";
			break;
		}
		out.push_back('{');
		size_t idx = 0;
		for (const auto &kv : obj) {
			if (indent > 0) {
				out.push_back('\n');
				out.append(static_cast<size_t>((depth + 1) *
							       indent),
					   ' ');
			}
			AppendEscapedString(out, kv.first);
			out += (indent > 0) ? ": " : ":";
			DumpValue(out, kv.second, indent, depth + 1);
			if (++idx < obj.size()) {
				out.push_back(',');
			}
		}
		if (indent > 0) {
			out.push_back('\n');
			out.append(static_cast<size_t>(depth * indent), ' ');
		}
		out.push_back('}');
		break;
	}
	}
}

void AppendUtf8(std::string &out, uint32_t cp)
{
	if (cp <= 0x7F) {
		out.push_back(static_cast<char>(cp));
	} else if (cp <= 0x7FF) {
		out.push_back(static_cast<char>(0xC0 | ((cp >> 6) & 0x1F)));
		out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
	} else if (cp <= 0xFFFF) {
		out.push_back(static_cast<char>(0xE0 | ((cp >> 12) & 0x0F)));
		out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
		out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
	} else if (cp <= 0x10FFFF) {
		out.push_back(static_cast<char>(0xF0 | ((cp >> 18) & 0x07)));
		out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
		out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
		out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
	}
}

class Parser {
public:
	explicit Parser(const std::string &src) : src_(src) {}

	bool ParseRoot(JsonValue &out, std::string &err)
	{
		SkipWs();
		if (!ParseValue(out, err, 0)) {
			return false;
		}
		SkipWs();
		if (pos_ != src_.size()) {
			err = "Unexpected trailing characters at offset " +
			      std::to_string(pos_);
			return false;
		}
		return true;
	}

private:
	static constexpr int kMaxDepth = 64;

	void SkipWs()
	{
		while (pos_ < src_.size() &&
		       (src_[pos_] == ' ' || src_[pos_] == '\t' ||
			src_[pos_] == '\r' || src_[pos_] == '\n')) {
			++pos_;
		}
	}

	bool Consume(const char *literal)
	{
		size_t i = 0;
		while (literal[i] != '\0') {
			if (pos_ + i >= src_.size() ||
			    src_[pos_ + i] != literal[i]) {
				return false;
			}
			++i;
		}
		pos_ += i;
		return true;
	}

	bool ParseHex4(uint32_t &out)
	{
		if (pos_ + 4 > src_.size()) {
			return false;
		}
		uint32_t val = 0;
		for (int i = 0; i < 4; ++i) {
			char c = src_[pos_++];
			val <<= 4;
			if (c >= '0' && c <= '9') {
				val |= static_cast<uint32_t>(c - '0');
			} else if (c >= 'a' && c <= 'f') {
				val |= static_cast<uint32_t>(10 + (c - 'a'));
			} else if (c >= 'A' && c <= 'F') {
				val |= static_cast<uint32_t>(10 + (c - 'A'));
			} else {
				return false;
			}
		}
		out = val;
		return true;
	}

	bool ParseString(std::string &out, std::string &err)
	{
		if (pos_ >= src_.size() || src_[pos_] != '"') {
			err = "Expected '\"' at offset " + std::to_string(pos_);
			return false;
		}
		++pos_;
		out.clear();
		while (pos_ < src_.size()) {
			unsigned char c = static_cast<unsigned char>(src_[pos_++]);
			if (c == '"') {
				return true;
			}
			if (c < 0x20) {
				err = "Unescaped control char in string";
				return false;
			}
			if (c == '\\') {
				if (pos_ >= src_.size()) {
					err = "Unterminated escape sequence";
					return false;
				}
				char esc = src_[pos_++];
				switch (esc) {
				case '"':
					out.push_back('"');
					break;
				case '\\':
					out.push_back('\\');
					break;
				case '/':
					out.push_back('/');
					break;
				case 'b':
					out.push_back('\b');
					break;
				case 'f':
					out.push_back('\f');
					break;
				case 'n':
					out.push_back('\n');
					break;
				case 'r':
					out.push_back('\r');
					break;
				case 't':
					out.push_back('\t');
					break;
				case 'u': {
					uint32_t cp = 0;
					if (!ParseHex4(cp)) {
						err = "Invalid \\u escape";
						return false;
					}
					if (cp >= 0xD800 && cp <= 0xDBFF) {
						if (pos_ + 2 <= src_.size() &&
						    src_[pos_] == '\\' &&
						    src_[pos_ + 1] == 'u') {
							pos_ += 2;
							uint32_t low = 0;
							if (!ParseHex4(low) ||
							    low < 0xDC00 ||
							    low > 0xDFFF) {
								err = "Invalid UTF-16 surrogate pair";
								return false;
							}
							cp = 0x10000 +
							     (((cp - 0xD800)
							       << 10) |
							      (low - 0xDC00));
						} else {
							err = "Missing low surrogate";
							return false;
						}
					}
					AppendUtf8(out, cp);
					break;
				}
				default:
					err = "Invalid escape character";
					return false;
				}
			} else {
				out.push_back(static_cast<char>(c));
			}
		}
		err = "Unterminated string literal";
		return false;
	}

	bool ParseNumber(JsonValue &out, std::string &err)
	{
		size_t start = pos_;
		if (pos_ < src_.size() && src_[pos_] == '-') {
			++pos_;
		}
		if (pos_ >= src_.size()) {
			err = "Invalid number";
			return false;
		}
		if (src_[pos_] == '0') {
			++pos_;
		} else if (std::isdigit(static_cast<unsigned char>(src_[pos_]))) {
			while (pos_ < src_.size() &&
			       std::isdigit(
				       static_cast<unsigned char>(src_[pos_]))) {
				++pos_;
			}
		} else {
			err = "Invalid number at offset " +
			      std::to_string(start);
			return false;
		}
		if (pos_ < src_.size() && src_[pos_] == '.') {
			++pos_;
			if (pos_ >= src_.size() ||
			    !std::isdigit(
				    static_cast<unsigned char>(src_[pos_]))) {
				err = "Invalid fraction in number";
				return false;
			}
			while (pos_ < src_.size() &&
			       std::isdigit(
				       static_cast<unsigned char>(src_[pos_]))) {
				++pos_;
			}
		}
		if (pos_ < src_.size() &&
		    (src_[pos_] == 'e' || src_[pos_] == 'E')) {
			++pos_;
			if (pos_ < src_.size() &&
			    (src_[pos_] == '+' || src_[pos_] == '-')) {
				++pos_;
			}
			if (pos_ >= src_.size() ||
			    !std::isdigit(
				    static_cast<unsigned char>(src_[pos_]))) {
				err = "Invalid exponent in number";
				return false;
			}
			while (pos_ < src_.size() &&
			       std::isdigit(
				       static_cast<unsigned char>(src_[pos_]))) {
				++pos_;
			}
		}
		std::string num_str = src_.substr(start, pos_ - start);
		char *end_ptr = nullptr;
		double val = std::strtod(num_str.c_str(), &end_ptr);
		if (end_ptr != num_str.c_str() + num_str.size()) {
			err = "Failed to parse number";
			return false;
		}
		out = JsonValue::MakeNumber(val);
		return true;
	}

	bool ParseValue(JsonValue &out, std::string &err, int depth)
	{
		if (depth > kMaxDepth) {
			err = "Maximum JSON nesting depth exceeded";
			return false;
		}
		SkipWs();
		if (pos_ >= src_.size()) {
			err = "Unexpected end of JSON input";
			return false;
		}
		char c = src_[pos_];
		if (c == 'n') {
			if (!Consume("null")) {
				err = "Invalid literal at offset " +
				      std::to_string(pos_);
				return false;
			}
			out = JsonValue();
			return true;
		}
		if (c == 't') {
			if (!Consume("true")) {
				err = "Invalid literal at offset " +
				      std::to_string(pos_);
				return false;
			}
			out = JsonValue::MakeBool(true);
			return true;
		}
		if (c == 'f') {
			if (!Consume("false")) {
				err = "Invalid literal at offset " +
				      std::to_string(pos_);
				return false;
			}
			out = JsonValue::MakeBool(false);
			return true;
		}
		if (c == '"') {
			std::string s;
			if (!ParseString(s, err)) {
				return false;
			}
			out = JsonValue::MakeString(std::move(s));
			return true;
		}
		if (c == '-' || std::isdigit(static_cast<unsigned char>(c))) {
			return ParseNumber(out, err);
		}
		if (c == '[') {
			++pos_;
			JsonValue arr = JsonValue::MakeArray();
			SkipWs();
			if (pos_ < src_.size() && src_[pos_] == ']') {
				++pos_;
				out = std::move(arr);
				return true;
			}
			while (true) {
				JsonValue elem;
				if (!ParseValue(elem, err, depth + 1)) {
					return false;
				}
				arr.push(std::move(elem));
				SkipWs();
				if (pos_ >= src_.size()) {
					err = "Unterminated array";
					return false;
				}
				if (src_[pos_] == ']') {
					++pos_;
					out = std::move(arr);
					return true;
				}
				if (src_[pos_] != ',') {
					err = "Expected ',' or ']' in array";
					return false;
				}
				++pos_;
			}
		}
		if (c == '{') {
			++pos_;
			JsonValue obj = JsonValue::MakeObject();
			SkipWs();
			if (pos_ < src_.size() && src_[pos_] == '}') {
				++pos_;
				out = std::move(obj);
				return true;
			}
			while (true) {
				SkipWs();
				std::string key;
				if (!ParseString(key, err)) {
					return false;
				}
				SkipWs();
				if (pos_ >= src_.size() || src_[pos_] != ':') {
					err = "Expected ':' after object key";
					return false;
				}
				++pos_;
				JsonValue val;
				if (!ParseValue(val, err, depth + 1)) {
					return false;
				}
				obj.set(key, std::move(val));
				SkipWs();
				if (pos_ >= src_.size()) {
					err = "Unterminated object";
					return false;
				}
				if (src_[pos_] == '}') {
					++pos_;
					out = std::move(obj);
					return true;
				}
				if (src_[pos_] != ',') {
					err = "Expected ',' or '}' in object";
					return false;
				}
				++pos_;
			}
		}
		err = "Unexpected character '" + std::string(1, c) +
		      "' at offset " + std::to_string(pos_);
		return false;
	}

	const std::string &src_;
	size_t pos_ = 0;
};

} // namespace

JsonValue::JsonValue() : type_(Type::Null) {}

JsonValue JsonValue::MakeBool(bool v)
{
	JsonValue j;
	j.type_ = Type::Bool;
	j.bool_val_ = v;
	return j;
}

JsonValue JsonValue::MakeNumber(double v)
{
	JsonValue j;
	j.type_ = Type::Number;
	j.num_val_ = v;
	return j;
}

JsonValue JsonValue::MakeInt(int64_t v)
{
	return MakeNumber(static_cast<double>(v));
}

JsonValue JsonValue::MakeString(std::string v)
{
	JsonValue j;
	j.type_ = Type::String;
	j.str_val_ = std::move(v);
	return j;
}

JsonValue JsonValue::MakeArray(Array v)
{
	JsonValue j;
	j.type_ = Type::Array;
	j.arr_val_ = std::move(v);
	return j;
}

JsonValue JsonValue::MakeObject(Object v)
{
	JsonValue j;
	j.type_ = Type::Object;
	j.obj_val_ = std::move(v);
	return j;
}

bool JsonValue::as_bool(bool fallback) const
{
	return is_bool() ? bool_val_ : fallback;
}

double JsonValue::as_number(double fallback) const
{
	return is_number() ? num_val_ : fallback;
}

int64_t JsonValue::as_int(int64_t fallback) const
{
	return is_number() ? static_cast<int64_t>(num_val_) : fallback;
}

const std::string &JsonValue::as_string() const
{
	return is_string() ? str_val_ : kEmptyString;
}

const JsonValue::Array &JsonValue::as_array() const
{
	return is_array() ? arr_val_ : kEmptyArray;
}

const JsonValue::Object &JsonValue::as_object() const
{
	return is_object() ? obj_val_ : kEmptyObject;
}

JsonValue::Array &JsonValue::mutable_array()
{
	if (!is_array()) {
		type_ = Type::Array;
		arr_val_.clear();
	}
	return arr_val_;
}

JsonValue::Object &JsonValue::mutable_object()
{
	if (!is_object()) {
		type_ = Type::Object;
		obj_val_.clear();
	}
	return obj_val_;
}

const JsonValue *JsonValue::get(const std::string &key) const
{
	if (!is_object()) {
		return nullptr;
	}
	auto it = obj_val_.find(key);
	return (it == obj_val_.end()) ? nullptr : &it->second;
}

bool JsonValue::has(const std::string &key) const
{
	return get(key) != nullptr;
}

void JsonValue::set(const std::string &key, JsonValue value)
{
	mutable_object()[key] = std::move(value);
}

void JsonValue::push(JsonValue value)
{
	mutable_array().push_back(std::move(value));
}

std::string JsonValue::Dump(int indent) const
{
	std::string out;
	DumpValue(out, *this, indent, 0);
	out.push_back('\n');
	return out;
}

bool JsonValue::Parse(const std::string &text, JsonValue &out,
		      std::string &error_out)
{
	Parser p(text);
	return p.ParseRoot(out, error_out);
}

} // namespace osgm
