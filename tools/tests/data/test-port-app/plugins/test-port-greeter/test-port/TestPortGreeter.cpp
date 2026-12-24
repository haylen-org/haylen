namespace test_port_greeter_plugin {

// The part of the plugin for the test port, which its backend compiles into the app and registers under the id of the plugin, so Lua calls it through "native.load".
class TestPortGreeter final {
  public:
    static const char* getGreeting() noexcept {
        return "Hello from the part of the plugin.";
    }
};

} // namespace test_port_greeter_plugin

extern "C" const char* test_port_greeter_greeting() {
    return test_port_greeter_plugin::TestPortGreeter::getGreeting();
}
