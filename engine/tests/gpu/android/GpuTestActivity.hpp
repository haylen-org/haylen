#pragma once

#include <android/native_activity.h>
#include <jni.h>

#include <atomic>
#include <filesystem>
#include <string>
#include <thread>
#include <vector>

namespace haylen::test {

// Runs the program of the test app of Android, the GPU tests or a benchmark that draws, since a program that adb starts reaches the Vulkan driver of some devices only from an app. The activity takes the variables of the program from the string array extra `environment` of its intent, hands those of GoogleTest to it as their arguments followed by the items of the string array extra `arguments`, copies the reference images and the shader packages of 3D from its assets into its files and runs the program on a thread of its own, whose output reaches the log under the tag `haylen-gpu-tests`. Once the program returns, the app finishes its activity and quits with its status.
class GpuTestActivity final {
  public:
    // The program that the app runs, which takes the arguments of a `main` function and returns the status of the app.
    using Program = int (*)(int argc, char** argv);

    GpuTestActivity() = delete;

    static void create(ANativeActivity* activity, Program run);
    [[nodiscard]] static std::filesystem::path getFilesDirectory();

  private:
    static constexpr const char* kLogTag = "haylen-gpu-tests";

    static inline bool started = false;
    static inline std::atomic<ANativeActivity*> shown = nullptr;
    static inline std::atomic<bool> finished = false;
    static inline int status = 1;
    static inline std::filesystem::path filesDirectory;
    static inline std::thread output;
    static inline Program program = nullptr;
    static inline std::vector<std::string> arguments;

    static void check(JNIEnv* env, const char* method);
    static void readEnvironment(ANativeActivity* activity);
    [[nodiscard]] static std::vector<std::string> readExtra(JNIEnv* env, jobject intent, const char* name);
    static void take(const std::string& name, const std::string& value);
    static void copyReferences(AAssetManager* assets);
    static void copyAssets(AAssetManager* assets, const std::string& source, const std::filesystem::path& target);
    static void forwardOutput();
    static void runProgram();
    static void destroy(ANativeActivity* activity);
};

} // namespace haylen::test
