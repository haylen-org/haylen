#include <cstdlib>
#include <cstring>
#include <stdexcept>
#include <string>

namespace web_side_module {

// The work of the side module goes through the stack, the memory, the strings and the exceptions of the C and C++ libraries, which the main module holds.
class Part {
  public:
    static int run(int length) {
        auto* text = static_cast<char*>(std::malloc(1));
        text = static_cast<char*>(std::realloc(text, static_cast<std::size_t>(length) + 1));
        std::memset(text, 'a', static_cast<std::size_t>(length));
        text[length] = '\0';
        const std::string copy = std::string(text) + "!";
        std::free(text);

        try {
            throw std::runtime_error(copy);
        } catch (const std::exception& exception) {
            return static_cast<int>(std::strlen(exception.what()));
        }
    }
};

} // namespace web_side_module

extern "C" int haylen_side_module_part(int length) {
    return web_side_module::Part::run(length);
}
