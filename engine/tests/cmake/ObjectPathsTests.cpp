#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <format>
#include <fstream>
#include <future>
#include <map>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "support/TestPaths.hpp"

namespace haylen::test {

// Reads every object that the build of the tree compiled and looks for the folders of the machine in it, in its file names, its debug information and its strings.
class ObjectPathsTest : public ::testing::Test {
  protected:
    // The place of a folder in the bytes of each object, found in one pass over the bytes for all folders at once.
    class FolderSearch final {
      public:
        explicit FolderSearch(std::vector<std::string> wanted) : folders(std::move(wanted)) {
            window = std::ranges::min(folders, {}, &std::string::size).size();
            steps.fill(window);
            for (const std::string& folder : folders) {
                for (std::size_t place = 0; place + 1 < window; ++place) {
                    std::size_t& step = steps[static_cast<std::uint8_t>(folder[place])];
                    step = std::min(step, window - 1 - place);
                }

                ends[static_cast<std::uint8_t>(folder[window - 1])] = true;
            }
        }

        // Answers the first path of the bytes that starts with one of the folders, or an empty text.
        [[nodiscard]] std::string_view find(std::string_view bytes) const {
            // The loop reads billions of bytes, also in builds without optimization, so it works on plain pointers.
            const char* const data = bytes.data();
            const std::size_t* const stepOf = steps.data();
            const bool* const isEnd = ends.data();
            for (std::size_t end = window - 1; end < bytes.size();) {
                const auto last = static_cast<std::uint8_t>(data[end]);
                if (isEnd[last]) {
                    const std::string_view rest = bytes.substr(end + 1 - window);
                    if (std::ranges::any_of(folders, [rest](const std::string& folder) { return rest.starts_with(folder); })) {
                        const auto stop = std::ranges::find_if(rest, [](char letter) { return static_cast<std::uint8_t>(letter) < 0x20; });
                        return {rest.begin(), stop};
                    }
                }

                end += stepOf[last];
            }

            return {};
        }

      private:
        std::vector<std::string> folders;
        std::size_t window = 0;
        std::array<std::size_t, 256> steps{};
        std::array<bool, 256> ends{};
    };

    // The folders as the build names them and as the system resolves them.
    static std::vector<std::string> listFolders() {
        std::vector<std::string> folders;
        for (const std::filesystem::path& folder : TestPaths::getMachineFolders()) {
            folders.push_back(folder.string());
            folders.push_back(std::filesystem::weakly_canonical(folder).string());
        }

        return folders;
    }

    // The objects of the build are the outputs of its compile commands, which CMake writes into `compile_commands.json` with one key on each line. The objects of an earlier source folder of a dependency, which stay in the tree once a new version or patch of the dependency moves its sources, and the probes that CMake compiles while it configures belong to no compile command, so they stay out.
    static std::vector<std::filesystem::path> listObjects() {
        static constexpr std::string_view kOutput = "\"output\": \"";
        const std::filesystem::path tree = TestPaths::getBuildTree();
        std::ifstream commands(tree / "compile_commands.json");
        std::vector<std::filesystem::path> objects;
        std::string line;
        while (std::getline(commands, line)) {
            const std::size_t key = line.find_first_not_of(' ');
            if (key == std::string::npos || !line.substr(key).starts_with(kOutput)) {
                continue;
            }

            const std::size_t start = key + kOutput.size();
            std::filesystem::path object = tree / line.substr(start, line.rfind('"') - start);
            if (std::filesystem::exists(object)) {
                objects.push_back(std::move(object));
            }
        }

        return objects;
    }

    // Searches the objects on every core and answers the path that each object names, by the object.
    static std::map<std::filesystem::path, std::string> findNamed(const std::vector<std::filesystem::path>& objects, const FolderSearch& search) {
        std::atomic<std::size_t> next = 0;
        // clang-format off
        const auto work = [&objects, &search, &next] {
            std::map<std::filesystem::path, std::string> named;
            std::string bytes;
            for (std::size_t index = next++; index < objects.size(); index = next++) {
                readObject(objects[index], bytes);
                const std::string_view path = search.find(bytes);
                if (!path.empty()) {
                    named.emplace(objects[index], path);
                }
            }

            return named;
        };
        // clang-format on

        std::vector<std::future<std::map<std::filesystem::path, std::string>>> workers;
        for (unsigned int count = std::max(1U, std::thread::hardware_concurrency()); count > 0; --count) {
            workers.push_back(std::async(std::launch::async, work));
        }

        std::map<std::filesystem::path, std::string> named;
        for (std::future<std::map<std::filesystem::path, std::string>>& worker : workers) {
            named.merge(worker.get());
        }

        return named;
    }

  private:
    static void readObject(const std::filesystem::path& object, std::string& bytes) {
        bytes.resize(std::filesystem::file_size(object));
        std::ifstream file(object, std::ios::binary);
        if (!file.read(bytes.data(), static_cast<std::streamsize>(bytes.size()))) {
            throw std::runtime_error(std::format("The object \"{}\" does not read.", object.string()));
        }
    }
};

TEST_F(ObjectPathsTest, ObjectsNameNoFolderOfTheMachine) {
    const std::vector<std::filesystem::path> objects = listObjects();
    ASSERT_FALSE(objects.empty()) << "The build of " << TestPaths::getBuildTree() << " holds no object to check.";

    for (const auto& [object, path] : findNamed(objects, FolderSearch(listFolders()))) {
        ADD_FAILURE() << object << " names \"" << path << "\", a path of the machine that built it.";
    }
}

} // namespace haylen::test
