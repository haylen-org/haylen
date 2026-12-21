#include "runtime/linux/Languages.hpp"

#include "runtime/Process.hpp"
#include "runtime/linux/LanguagesReader.hpp"
#include "runtime/linux/SystemReader.hpp"

namespace haylen::platform::linux {

void Languages::observe() {
    Process::getCurrent().getSystemState().reportLanguages(LanguagesReader::read(SystemReader::readVariable("LANGUAGE"), SystemReader::readVariable("LC_ALL"), SystemReader::readVariable("LC_MESSAGES"), SystemReader::readVariable("LANG")));
}

// The languages never change while the process runs, so there is nothing to stop hearing.
void Languages::stop() {}

} // namespace haylen::platform::linux
