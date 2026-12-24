#include "{{NAME}}Contract.hpp"

#include "haylen/contract/c/HaylenCore.h"

namespace {{SYMBOL}}_plugin {

HaylenString {{NAME}}Contract::text(std::string_view value) {
    return {value.data(), value.size()};
}

HaylenResult {{NAME}}Contract::fail(HaylenError* error, std::string_view message) {
    if (error != nullptr && error->write != nullptr) {
        error->write(error->user, text(message), text({}));
    }

    return HAYLEN_RESULT_FAILED;
}

HaylenResult {{NAME}}Contract::write(const HaylenObject& log, std::string_view message, HaylenError* error) {
    HaylenCoreLogContext context{};
    context.header.type = HAYLEN_CORE_LOG_CONTEXT_TYPE;
    context.plugin = text(kId);

    HaylenCoreLogRecord record{};
    record.header.type = HAYLEN_CORE_LOG_RECORD_TYPE;
    record.header.next = &context.header;
    record.level = HAYLEN_CORE_LOG_LEVEL_INFO;
    record.message = text(message);
    const auto* table = static_cast<const HaylenCoreLogTable*>(log.table);
    return table->write(log.self, &record, error);
}

} // namespace {{SYMBOL}}_plugin
