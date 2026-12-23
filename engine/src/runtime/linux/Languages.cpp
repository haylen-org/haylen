#include "runtime/linux/Languages.hpp"

#include "runtime/Process.hpp"
#include "runtime/linux/LanguagesReader.hpp"
#include "runtime/linux/System.hpp"

namespace haylen::platform::linux {

void Languages::observe() {
    Process::getCurrent().getSystemState().reportLanguages(LanguagesReader::read(System::readVariable("LANGUAGE"), System::readVariable("LC_ALL"), System::readVariable("LC_MESSAGES"), System::readVariable("LANG")));
}

// The languages never change while the process runs, so there is nothing to stop hearing.
void Languages::stop() {}

} // namespace haylen::platform::linux
