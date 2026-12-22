#include "jsonparser.hpp"
#include <cctype>
#include <climits>
#include <cstdint>
#include <charconv>

using namespace std;

void JsonParser::skipWhitespace(const string& json, size_t& pos){
    while(pos < json.length() && isspace((unsigned char)json[pos])){
        pos++;
    }
}

bool JsonParser::parseString(const string& json, size_t& pos, string& result){
    result.clear();

    if (pos >= json.length() || json[pos] != '"') return false;

    pos++;

    while (pos < json.length()){
        char c = json[pos++];

        if (c == '"') return true;

        if (c == '\\'){
            if (pos >= json.length()) return false;

            char escaped = json[pos++];

            switch (escaped){
                case '"': result += '"'; break;
                case '\\': result += '\\'; break;
                case '/': result += '/'; break;
                case 'n': result += '\n'; break;
                case 't': result += '\t'; break;
                case 'r': result += '\r'; break;
                case 'b': result += '\b'; break;
                case 'f': result += '\f'; break;
                case 'u': {
                    if (json.size() - pos < 4){
                        return false;
                    }

                    unsigned int code = 0;

                    const char* p = json.data() + pos;

                    auto r = from_chars(p, p + 4, code, 16);

                    if (r.ec != errc{} || r.ptr != p + 4 || code > 127){
                        return false;
                    }

                    result += static_cast<char>(code);
                    pos += 4;

                    break;
                }
                
                default: return false;
            }
        }else{
            if ((unsigned char)c < 32) return false;

            result += c;
        }
    }

    return false;
}

JsonValue* JsonParser::parseObject(const string& json, size_t& pos){
    if (pos >= json.length() || json[pos] != '{') return nullptr;
    pos++;

    JsonValue* object = new JsonValue();
    object->setObject();

    skipWhitespace(json, pos);

    if (pos <= json.length() && json[pos] == '}'){
        pos++;
        return object;
    }

    while(pos < json.length()){
        skipWhitespace(json, pos);

        if (pos >= json.length() || json[pos] != '"'){
            delete object;
            return nullptr;
        }

        string key;

        if (!parseString(json, pos, key) || object->find(key) != nullptr){
            delete object;
            return nullptr;
        }
        skipWhitespace(json, pos);

        if (pos >= json.length() || json[pos] != ':'){
            delete object;
            return nullptr;
        }

        pos++;
        skipWhitespace(json, pos);
        JsonValue* value = parseValue(json, pos);

        if (value == nullptr){
            delete object;
            return nullptr;
        }

        value->setKey(key);
        object->addChild(value);

        skipWhitespace(json, pos);

        if (pos < json.length() && json[pos] == '}'){
            pos++;
            return object;
        }

        if (pos >= json.length() || json[pos] != ','){
            delete object;
            return nullptr;
        }

        pos++;
    }

    delete object;
    return nullptr;
}

JsonValue* JsonParser::parseArray(const string& json, size_t& pos) {
    if (pos >= json.length() || json[pos] != '[') return nullptr;

    pos++;

    JsonValue* array = new JsonValue();
    array->setArray();

    skipWhitespace(json, pos);

    if (pos < json.length() && json[pos] == ']'){
        pos++;
        return array;
    }

    while (pos < json.length()){
        skipWhitespace(json, pos);

        JsonValue* value = parseValue(json, pos);

        if (value == nullptr){
            delete array;
            return nullptr;
        }

        array->addChild(value);

        skipWhitespace(json, pos);

        if (pos < json.length() && json[pos] == ']'){
            pos++;
            return array;
        }

        if (pos >= json.length() || json[pos] != ','){
            delete array;
            return nullptr;
        }

        pos++;
    }

    delete array;
    return nullptr;
}


JsonValue* JsonParser::parseValue(const string& json, size_t& pos) {
    skipWhitespace(json, pos);

    if (pos >= json.length()) return nullptr;

    if (json[pos] == '{') {
        return parseObject(json, pos);
    }

    if (json[pos] == '[') {
        return parseArray(json, pos);
    }

    if (json[pos] == '"'){
    string text;
    if (!parseString(json, pos, text)) return nullptr;
    return new JsonValue(text);
    }

    if (json.compare(pos, 4, "null") == 0) {
        pos += 4;
        return new JsonValue();
    }

    if (json[pos] == '-' || isdigit((unsigned char)json[pos])){
        bool negative = false;

        if (json[pos] == '-'){
            negative = true;
            pos++;
        }

        if (pos >= json.length() || !isdigit((unsigned char)json[pos])) return nullptr;

        if (json[pos] == '0' && pos + 1 < json.length() && isdigit((unsigned char)json[pos + 1])) return nullptr;

        int32_t number = 0;

        while (pos < json.length() && isdigit((unsigned char)json[pos])){
            int32_t digit = json[pos] - '0';

            if (negative){
                if (number < (INT32_MIN + digit) / 10) return nullptr;

                number = number * 10 - digit;
            }else{
                if (number > (INT32_MAX - digit) / 10) return nullptr;

                number = number * 10 + digit;
            }

            pos++;
        }

        return new JsonValue(number);
    }

    return nullptr;
}

JsonValue* JsonParser::parse(const string& json) {
    size_t pos = 0;

    JsonValue* root = parseValue(json, pos);

    if (root == nullptr) return nullptr;

    skipWhitespace(json, pos);

    if (pos != json.length()) {
        delete root;
        return nullptr;
    }

    return root;
}


string JsonParser::escapeString(const string& text) {
    string result = "";

    const char* hex = "0123456789abcdef";

    for (size_t i = 0; i < text.length(); i++) {
        unsigned char c = (unsigned char)text[i];

        switch (c) {
            case '"': result += "\\\""; break;
            case '\\': result += "\\\\"; break;
            case '\n': result += "\\n"; break;
            case '\t': result += "\\t"; break;
            case '\r': result += "\\r"; break;
            case '\b': result += "\\b"; break;
            case '\f': result += "\\f"; break;

            default:
                if (c < 32) {
                    result += "\\u00";
                    result += hex[c >> 4];
                    result += hex[c & 15];
                } else {
                    result += (char)c;
                }
                break;
        }
    }

    return result;
}

string JsonParser::stringify(const JsonValue* value) {
    if (value == nullptr) return "null";

    switch (value->getType()) {
        case JSON_NULL:
            return "null";

        case JSON_INT:
            return value->getValue();

        case JSON_STRING:
            return "\"" + escapeString(value->getValue()) + "\"";

        case JSON_OBJECT: {
            string result = "{";
            JsonValue* cur = value->getChild();

            while (cur != nullptr) {
                if (cur != value->getChild()) result += ",";

                result += "\"" + escapeString(cur->getKey()) + "\":";
                result += stringify(cur);

                cur = cur->getNext();
            }

            result += "}";
            return result;
        }

        case JSON_ARRAY: {
            string result = "[";
            JsonValue* cur = value->getChild();

            while (cur != nullptr) {
                if (cur != value->getChild()) result += ",";

                result += stringify(cur);
                cur = cur->getNext();
            }

            result += "]";
            return result;
        }
    }

    return "null";
}


