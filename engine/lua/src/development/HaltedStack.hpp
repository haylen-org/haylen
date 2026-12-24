#pragma once

#include <lua.hpp>

#include <cstdint>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

#include "haylen/core/Json.hpp"

namespace haylen::lua::development {

// What the person looks at while the debugger halts the app: the levels of the stack of the coroutine that halted, the scopes of each level and the values inside them, which the client names by the numbers that this view hands out, as the Debug Adapter Protocol describes them. Looking reads raw values only, so it never runs a metamethod of the app, and the values it handed out stay in a table of the registry until the view ends. A page cannot halt, so there the view keeps the frames of an error with their values before the stack unwinds, and the person looks at them while the app runs on.
class HaltedStack final {
  public:
    // The longest text of a string value that a variable shows.
    static constexpr std::size_t kMaxText = 1000;

    // The most values that one expansion lists when the client names no count, whose last line then tells how many more there are.
    static constexpr int kMaxChildren = 1000;

    // The most frames that one response lists, whose total tells the client how many there are, so it asks for the next ones.
    static constexpr int kMaxFrames = 1000;

    // The most frames that a kept view holds, the innermost ones.
    static constexpr int kMaxKeptFrames = 100;

    // A view of the stack of the coroutine from the level on, which is 0 for the function that runs and 1 when a native function of the engine halted it, such as a message handler. The view counts the references that it hands out in `lastReference`, which the views of one debugger share, so a reference never names a value of another view.
    HaltedStack(lua_State* thread, int firstLevel, int& lastReference);
    ~HaltedStack();

    HaltedStack(const HaltedStack&) = delete;
    HaltedStack& operator=(const HaltedStack&) = delete;

    // Takes the innermost frames with their functions and locals out of the stack, so the view outlives it, and reads them through the main thread from then on. Returns false and keeps nothing on a stack without room to read it.
    [[nodiscard]] bool keep(lua_State* mainThread);

    // The count of the levels of the stack of a coroutine, which reads few of them, since Lua walks the stack from its top to each level.
    [[nodiscard]] static int getDepth(lua_State* thread);

    // The body of a `stackTrace` response from the frame at the index, with at most the count of frames, or `kMaxFrames` with a count of 0, and the total of the stack.
    [[nodiscard]] haylen::core::Json getFrames(int start, int levels) const;

    // The body of a `scopes` response, or null for a frame that does not exist.
    [[nodiscard]] haylen::core::Json getScopes(int frameId);

    // The body of a `variables` response, or null for a reference that this view never handed out.
    [[nodiscard]] haylen::core::Json getVariables(int reference, int start, int count);

    // Pushes the environment that an evaluation in the frame sees: its locals, then its upvalues, then the globals of its function, which assignments to other names reach. Returns false and pushes nothing for a frame that does not exist.
    [[nodiscard]] bool pushEnvironment(int frameId);

    // Describes the value at the index as a variable with the name, as the `variables` and `evaluate` responses list it, with a reference for a value that holds more values.
    [[nodiscard]] haylen::core::Json describe(const std::string& name, int index);

    // The text that a variable shows for the value at the index.
    [[nodiscard]] static std::string formatValue(lua_State* L, int index);

  private:
    enum class Kind : std::uint8_t {
        Locals,
        Upvalues,
        Globals,
        Value,
    };

    // What a reference names: the scope of a frame or a value of the registry table.
    struct Handle {
        Kind kind = Kind::Value;
        int frameId = 0;
        int slot = 0;
    };

    // A local of a kept frame with the slot of its value in the registry table.
    struct KeptLocal {
        std::string name;
        int slot = 0;
    };

    // A frame that outlives the stack, with the slot of its function, which holds its upvalues and its globals.
    struct KeptFrame {
        int function = 0;
        std::vector<KeptLocal> locals{};
    };

    // Hears the name of a local whose value is on top of the stack.
    using LocalVisitor = std::function<void(const std::string& name)>;

    // One value that an expansion lists, with what it sorts by: integer keys first in order, then the others by their name.
    struct Child {
        bool numbered = false;
        lua_Integer number = 0;
        std::string name;
        haylen::core::Json variable{};
    };

    [[nodiscard]] bool findLevel(int frameId, lua_Debug& level) const;
    [[nodiscard]] int addHandle(Handle handle);
    [[nodiscard]] bool isKept() const noexcept {
        return !keptFrames.is_null();
    }

    // Adds the value at the index to the registry table and returns its slot.
    int storeValue(int index);
    void pushValue(int slot);

    // Pushes the function of the frame, or returns false and pushes nothing for a frame that does not exist.
    [[nodiscard]] bool pushFunction(int frameId);

    // Visits the locals of the frame in the order of the code without the temporaries of Lua, and then its extra arguments, which count from 1 as `(vararg 1)`.
    void visitLocals(int frameId, const LocalVisitor& visit);
    [[nodiscard]] static std::string describeFunction(const lua_Debug& level);
    [[nodiscard]] static std::string describeKey(lua_State* L, int index);
    [[nodiscard]] static std::string quote(std::string_view text);

    // Pushes the `_ENV` of the function at the index, or the global table when it has none.
    static void pushGlobals(lua_State* L, int function);

    void listChildren(const Handle& handle, std::vector<Child>& children);
    void listUpvalues(int function, std::vector<Child>& children);
    void listTable(int table, std::vector<Child>& children);
    void listUserdata(int userdata, std::vector<Child>& children);
    void listProperties(int userdata, int getters, std::vector<Child>& children);

    // The metamethods of the environment of an evaluation, which tell the names of the frame from the globals.
    static int readName(lua_State* L);
    static int writeName(lua_State* L);

    lua_State* state;
    int first;
    int& references;
    int values = LUA_NOREF;
    int valueCount = 0;
    std::unordered_map<int, Handle> handles;

    // The body of the `stackTrace` response with every kept frame, or null while the view reads the stack itself.
    haylen::core::Json keptFrames;
    std::vector<KeptFrame> kept;
};

} // namespace haylen::lua::development
