#include <jni.h>

#include <cstdio>
#include <fstream>
#include <string>
#include <sys/stat.h>
#include <sys/system_properties.h>

namespace {

// Places where a su binary usually ends up on a rooted device.
constexpr const char* kSuPaths[] = {
    "/system/xbin/su",
    "/system/bin/su",
    "/sbin/su",
    "/system/sbin/su",
    "/vendor/bin/su",
    "/su/bin/su",
    "/data/local/xbin/su",
    "/data/local/bin/su",
    "/data/local/su",
};

bool fileExists(const char* path) {
    struct stat buffer {};
    return stat(path, &buffer) == 0;
}

// Returns the first su path that exists, or an empty string.
std::string findSu() {
    for (const char* path : kSuPaths) {
        if (fileExists(path)) return path;
    }
    return "";
}

std::string readProperty(const char* name) {
    char value[PROP_VALUE_MAX] = {0};
    __system_property_get(name, value);
    return value;
}

// First line of a small file such as /sys/fs/selinux/enforce, or "" if unreadable.
std::string readFirstLine(const char* path) {
    std::ifstream file(path);
    std::string line;
    if (file) std::getline(file, line);
    return line;
}

// Escapes a value for use inside a JSON string.
std::string jsonEscape(const std::string& in) {
    std::string out;
    out.reserve(in.size());
    for (char c : in) {
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (static_cast<unsigned char>(c) < 0x20) {
                    char buf[7];
                    snprintf(buf, sizeof(buf), "\\u%04x", c);
                    out += buf;
                } else {
                    out += c;
                }
        }
    }
    return out;
}

std::string field(const char* key, const std::string& value) {
    return std::string("\"") + key + "\":\"" + jsonEscape(value) + "\"";
}

}  // namespace

// Runs every check and returns one JSON object. The keys match what
// scoreFromReport() in MainActivity.kt reads.
extern "C"
JNIEXPORT jstring JNICALL
Java_com_abdulmuhg_rootintegritydetector_NativeChecker_nativeCheck(JNIEnv* env, jobject /*thiz*/) {
    const std::string suPath = findSu();

    std::string json = "{";
    json += std::string("\"suFound\":") + (suPath.empty() ? "false" : "true") + ",";
    json += field("suPath", suPath) + ",";
    json += field("roBuildTags", readProperty("ro.build.tags")) + ",";
    json += field("roDebuggable", readProperty("ro.debuggable")) + ",";
    json += field("roSecure", readProperty("ro.secure")) + ",";
    json += field("selinuxEnforce", readFirstLine("/sys/fs/selinux/enforce"));
    json += "}";

    return env->NewStringUTF(json.c_str());
}
