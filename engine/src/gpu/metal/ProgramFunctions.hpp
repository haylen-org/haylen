#pragma once

#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#import <Metal/Metal.h>

namespace haylen::gpu::metal {

// The functions of the stages of a program with the values of its constants, which the programs that share a library each set for themselves. Metal compiles a function again as it takes its values, which can take seconds for a large surface on a modest device, so a program that is made sets none, and the first pipeline that needs the functions does: one that compiles in the background on the threads of Metal, and any other one on the thread that asks. The functions outlive their program while a pipeline still compiles with them. Every method may run on any thread.
class ProgramFunctions final : public std::enable_shared_from_this<ProgramFunctions> {
  public:
    // A stage by its library and the name of its function there.
    struct Stage {
        id<MTLLibrary> library = nil;
        std::string entry;
    };

    // Throws when a library has no function of the name. The functions carry the label unless it is empty.
    ProgramFunctions(std::span<const Stage> stages, std::uint64_t constants, std::string_view program, std::string_view label);

    ProgramFunctions(const ProgramFunctions&) = delete;
    ProgramFunctions& operator=(const ProgramFunctions&) = delete;

    // Sets the constants on the threads of Metal unless that began before, and calls back once every function has them or was refused, at once when they are there already.
    void prepare(std::function<void()> done);

    // The function of a stage, whose constants this sets or waits for. Throws when Metal refused them.
    [[nodiscard]] id<MTLFunction> get(std::size_t stage);

  private:
    enum class State : unsigned char {
        Plain,
        Setting,
        Set,
    };

    struct Function {
        id<MTLLibrary> library = nil;
        id<MTLFunction> function = nil;
        std::string entry;
        bool takesConstants = false;
    };

    [[nodiscard]] MTLFunctionConstantValues* makeValues() const;

    // Takes what Metal made of a stage, and lets everybody go on who waits once it was the last one.
    void receive(std::size_t stage, id<MTLFunction> made, NSError* error);

    const std::string name;
    const std::uint64_t values;
    std::mutex mutex;
    std::condition_variable set;
    std::vector<Function> functions;
    std::vector<std::function<void()>> waiting;
    std::string failure;
    std::size_t missing = 0;
    State state = State::Set;
};

} // namespace haylen::gpu::metal
