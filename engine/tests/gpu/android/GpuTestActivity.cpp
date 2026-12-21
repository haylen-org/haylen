#include "gpu/android/GpuTestActivity.hpp"

#include <android/asset_manager.h>
#include <android/log.h>
#include <android/window.h>
#include <jni.h>
#include <unistd.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <iterator>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "gpu/support/GpuTestFiles.hpp"
#include "support/TestFiles.hpp"
#include "support/TestShaders.hpp"

namespace haylen::test {

void GpuTestActivity::create(ANativeActivity* activity, Program run) {
    shown = activity;
    activity->callbacks->onDestroy = &GpuTestActivity::destroy;

    // A change of configuration creates the activity again in the same process, while the program already runs.
    if (started) {
        return;
    }

    started = true;
    program = run;
    filesDirectory = activity->internalDataPath;
    ANativeActivity_setWindowFlags(activity, AWINDOW_FLAG_KEEP_SCREEN_ON, 0);

    readEnvironment(activity);
    const std::filesystem::path temporary = filesDirectory / "tmp";
    std::filesystem::create_directories(temporary);
    setenv("TMPDIR", temporary.c_str(), 1);
    copyReferences(activity->assetManager);

    forwardOutput();
    std::thread(&GpuTestActivity::runProgram).detach();
}

std::filesystem::path GpuTestActivity::getFilesDirectory() {
    return filesDirectory;
}

void GpuTestActivity::check(JNIEnv* env, const char* method) {
    if (env->ExceptionCheck() == JNI_FALSE) {
        return;
    }

    env->ExceptionDescribe();
    env->ExceptionClear();
    throw std::runtime_error(std::string("The Java method \"") + method + "\" of the GPU test app threw an exception.");
}

// Each item of the extra `environment` is a variable as `NAME=value`, which the program reads once it starts, and the items of the extra `arguments` follow the arguments that the variables of GoogleTest stand for.
void GpuTestActivity::readEnvironment(ANativeActivity* activity) {
    JNIEnv* env = activity->env;
    const jmethodID getIntent = env->GetMethodID(env->GetObjectClass(activity->clazz), "getIntent", "()Landroid/content/Intent;");
    check(env, "getIntent");
    const jobject intent = env->CallObjectMethod(activity->clazz, getIntent);
    check(env, "getIntent");

    for (const std::string& item : readExtra(env, intent, "environment")) {
        const std::string_view variable(item);
        if (const std::size_t equals = variable.find('='); equals != std::string_view::npos) {
            take(std::string(variable.substr(0, equals)), std::string(variable.substr(equals + 1)));
        }
    }

    std::vector<std::string> extra = readExtra(env, intent, "arguments");
    arguments.insert(arguments.end(), std::make_move_iterator(extra.begin()), std::make_move_iterator(extra.end()));
}

// An intent without the extra holds no items.
std::vector<std::string> GpuTestActivity::readExtra(JNIEnv* env, jobject intent, const char* name) {
    const jmethodID getExtra = env->GetMethodID(env->GetObjectClass(intent), "getStringArrayExtra", "(Ljava/lang/String;)[Ljava/lang/String;");
    check(env, "getStringArrayExtra");
    const auto values = static_cast<jobjectArray>(env->CallObjectMethod(intent, getExtra, env->NewStringUTF(name)));
    check(env, "getStringArrayExtra");

    std::vector<std::string> items;
    if (values == nullptr) {
        return items;
    }

    for (jsize index = 0; index < env->GetArrayLength(values); ++index) {
        const auto value = static_cast<jstring>(env->GetObjectArrayElement(values, index));
        const char* characters = env->GetStringUTFChars(value, nullptr);
        items.emplace_back(characters);
        env->ReleaseStringUTFChars(value, characters);
        env->DeleteLocalRef(value);
    }

    return items;
}

// GoogleTest reads its variables when the library loads, before the activity starts, so they reach it as the arguments they stand for.
void GpuTestActivity::take(const std::string& name, const std::string& value) {
    constexpr std::string_view kGoogleTest = "GTEST_";
    if (!name.starts_with(kGoogleTest)) {
        setenv(name.c_str(), value.c_str(), 1);
        return;
    }

    std::string flag = "--gtest_" + name.substr(kGoogleTest.size()) + "=" + value;
    std::transform(flag.begin(), flag.begin() + static_cast<std::ptrdiff_t>(flag.find('=')), flag.begin(), [](char character) { return static_cast<char>(std::tolower(static_cast<unsigned char>(character))); });
    arguments.push_back(std::move(flag));
}

// A folder of the assets lists only its files, so each folder of the references, such as `3d/` of the reference cases of the 3D renderer, copies on its own after the folder that holds it.
void GpuTestActivity::copyReferences(AAssetManager* assets) {
    copyAssets(assets, "gpu", GpuTestFiles::getReferencesDirectory());
    copyAssets(assets, "gpu/3d", GpuTestFiles::getReferencesDirectory() / "3d");
    copyAssets(assets, "shaders/haylen-shaders", TestShaders::getFolder() / "haylen-shaders");
}

void GpuTestActivity::copyAssets(AAssetManager* assets, const std::string& source, const std::filesystem::path& target) {
    std::filesystem::remove_all(target);
    std::filesystem::create_directories(target);

    const std::unique_ptr<AAssetDir, decltype(&AAssetDir_close)> folder(AAssetManager_openDir(assets, source.c_str()), AAssetDir_close);
    if (folder == nullptr) {
        throw std::runtime_error("The GPU test app has no folder \"" + source + "\" in its assets.");
    }

    std::array<std::uint8_t, 65536> buffer{};
    while (const char* name = AAssetDir_getNextFileName(folder.get())) {
        const std::string path = source + "/" + name;
        const std::unique_ptr<AAsset, decltype(&AAsset_close)> asset(AAssetManager_open(assets, path.c_str(), AASSET_MODE_STREAMING), AAsset_close);
        if (asset == nullptr) {
            throw std::runtime_error("The GPU test app could not open its asset \"" + path + "\".");
        }

        std::vector<std::uint8_t> bytes;
        int read = AAsset_read(asset.get(), buffer.data(), buffer.size());
        while (read > 0) {
            bytes.insert(bytes.end(), buffer.begin(), buffer.begin() + read);
            read = AAsset_read(asset.get(), buffer.data(), buffer.size());
        }

        if (read < 0) {
            throw std::runtime_error("The GPU test app could not read its asset \"" + path + "\".");
        }

        TestFiles::write(target / name, bytes);
    }
}

// The output of the tests goes through a pipe into the log line by line, since the standard output of an app reaches nothing.
void GpuTestActivity::forwardOutput() {
    std::array<int, 2> ends{};
    if (pipe(ends.data()) != 0) {
        throw std::runtime_error("The GPU test app could not make the pipe of its output.");
    }

    if (dup2(ends[1], STDOUT_FILENO) < 0 || dup2(ends[1], STDERR_FILENO) < 0) {
        throw std::runtime_error("The GPU test app could not send its output into the pipe.");
    }

    close(ends[1]);
    FILE* stream = fdopen(ends[0], "r");
    if (stream == nullptr) {
        throw std::runtime_error("The GPU test app could not read the pipe of its output.");
    }

    std::setvbuf(stdout, nullptr, _IOLBF, 0);
    std::setvbuf(stderr, nullptr, _IONBF, 0);

    // clang-format off
    output = std::thread([stream] {
        std::array<char, 4096> line{};
        while (std::fgets(line.data(), static_cast<int>(line.size()), stream) != nullptr) {
            std::string text(line.data());
            if (!text.empty() && text.back() == '\n') {
                text.pop_back();
            }

            __android_log_write(ANDROID_LOG_INFO, kLogTag, text.c_str());
        }

        std::fclose(stream);
    });
    // clang-format on
}

void GpuTestActivity::runProgram() {
    std::string name = "haylen-gpu-tests";
    std::vector<char*> values{name.data()};
    for (std::string& argument : arguments) {
        values.push_back(argument.data());
    }

    const int count = static_cast<int>(values.size());
    values.push_back(nullptr);
    status = program(count, values.data());

    // The log takes the last lines once both ends of the pipe close.
    std::fflush(stdout);
    close(STDOUT_FILENO);
    close(STDERR_FILENO);
    output.join();

    // A process that quits while its activity shows makes the system start the activity again with the intent it had, so the activity finishes first and the process quits once it is gone.
    finished = true;
    ANativeActivity_finish(shown.load());
}

void GpuTestActivity::destroy(ANativeActivity*) {
    if (finished) {
        std::_Exit(status);
    }
}

} // namespace haylen::test
