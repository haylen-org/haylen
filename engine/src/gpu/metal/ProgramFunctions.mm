#include "gpu/metal/ProgramFunctions.hpp"

#include <format>
#include <limits>
#include <stdexcept>
#include <utility>

#include "haylen/platform/BoundaryGuard.hpp"

namespace haylen::gpu::metal {

// A function that declares no constants is used as its library holds it.
ProgramFunctions::ProgramFunctions(std::span<const Stage> stages, std::uint64_t constants, std::string_view program, std::string_view label) : name(program), values(constants) {
    for (const Stage& stage : stages) {
        @autoreleasepool {
            id<MTLFunction> plain = [stage.library newFunctionWithName:[NSString stringWithUTF8String:stage.entry.c_str()]];
            const bool takes = plain != nil && plain.functionConstantsDictionary.count > 0;
            functions.push_back({.library = stage.library, .function = plain, .entry = stage.entry, .takesConstants = takes});
            missing += takes ? 1 : 0;
            if (plain != nil && !label.empty()) {
                plain.label = [[NSString alloc] initWithBytes:label.data() length:label.size() encoding:NSUTF8StringEncoding];
            }
        }

        if (functions.back().function == nil) {
            throw std::runtime_error(std::format("The program \"{}\" has no function \"{}\" in the library of its stage.", name, stage.entry));
        }
    }

    state = missing > 0 ? State::Plain : State::Set;
}

// The constants that the program leaves out keep the false that the code gives them.
MTLFunctionConstantValues* ProgramFunctions::makeValues() const {
    MTLFunctionConstantValues* made = [MTLFunctionConstantValues new];
    const BOOL enabled = YES;
    for (NSUInteger index = 0; index < std::numeric_limits<std::uint64_t>::digits; ++index) {
        if (((values >> index) & 1U) != 0) {
            [made setConstantValue:&enabled type:MTLDataTypeBool atIndex:index];
        }
    }

    return made;
}

void ProgramFunctions::prepare(std::function<void()> done) {
    {
        std::unique_lock lock(mutex);
        if (state == State::Set) {
            lock.unlock();
            done();
            return;
        }

        waiting.push_back(std::move(done));
        if (std::exchange(state, State::Setting) == State::Setting) {
            return;
        }
    }

    const std::shared_ptr<ProgramFunctions> held = shared_from_this();
    @autoreleasepool {
        MTLFunctionConstantValues* made = makeValues();
        for (std::size_t stage = 0; stage < functions.size(); ++stage) {
            const Function& function = functions[stage];
            if (!function.takesConstants) {
                continue;
            }

            // clang-format off
            [function.library newFunctionWithName:[NSString stringWithUTF8String:function.entry.c_str()] constantValues:made completionHandler:^(id<MTLFunction> specialized, NSError* error) {
                platform::BoundaryGuard::run("newFunctionWithName", [&] { held->receive(stage, specialized, error); });
            }];
            // clang-format on
        }
    }
}

id<MTLFunction> ProgramFunctions::get(std::size_t stage) {
    std::unique_lock lock(mutex);
    const bool sets = state == State::Plain;
    if (sets) {
        state = State::Setting;
        lock.unlock();
        @autoreleasepool {
            MTLFunctionConstantValues* made = makeValues();
            for (std::size_t index = 0; index < functions.size(); ++index) {
                if (functions[index].takesConstants) {
                    NSError* error = nil;
                    id<MTLFunction> specialized = [functions[index].library newFunctionWithName:[NSString stringWithUTF8String:functions[index].entry.c_str()] constantValues:made error:&error];
                    receive(index, specialized, error);
                }
            }
        }

        lock.lock();
    }

    set.wait(lock, [this] { return state == State::Set; });
    if (!failure.empty()) {
        throw std::runtime_error(failure);
    }

    return functions[stage].function;
}

void ProgramFunctions::receive(std::size_t stage, id<MTLFunction> made, NSError* error) {
    std::vector<std::function<void()>> released;
    {
        const std::scoped_lock lock(mutex);
        if (made == nil) {
            failure = std::format("The program \"{}\" does not take the values of its constants on Metal. {}", name, error == nil ? "It gave no reason." : error.localizedDescription.UTF8String);
        } else {
            made.label = functions[stage].function.label;
            functions[stage].function = made;
        }

        --missing;
        if (missing > 0) {
            return;
        }

        state = State::Set;
        released.swap(waiting);
    }

    set.notify_all();
    for (const std::function<void()>& next : released) {
        next();
    }
}

} // namespace haylen::gpu::metal
