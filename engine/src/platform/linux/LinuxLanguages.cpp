#include "platform/linux/LinuxLanguages.hpp"

#include "platform/Process.hpp"
#include "platform/linux/LinuxLanguagesReader.hpp"
#include "platform/linux/LinuxSystemReader.hpp"

namespace haylen::platform {

void LinuxLanguages::observe() {
    Process::getCurrent().getSystemState().reportLanguages(LinuxLanguagesReader::read(LinuxSystemReader::readVariable("LANGUAGE"), LinuxSystemReader::readVariable("LC_ALL"), LinuxSystemReader::readVariable("LC_MESSAGES"), LinuxSystemReader::readVariable("LANG")));
}

// The languages never change while the process runs, so there is nothing to stop hearing.
void LinuxLanguages::stop() {}

} // namespace haylen::platform
