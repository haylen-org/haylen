#include "platform/PageShaders.hpp"

#include "haylen/core/EnumNames.hpp"
#include "platform/web/PageShaderFiles.hpp"
#include "platform/web/PageShaderPackage.hpp"

namespace haylen::platform {

std::shared_ptr<const io::Package> PageShaders::open(gpu::Api api) {
    web::PageShaderFiles::forgetFailures();
    return std::make_shared<web::PageShaderPackage>(core::EnumNames<gpu::Api>::name(api));
}

void PageShaders::prepare(gpu::Api api) {
    static_cast<void>(web::PageShaderFiles::request(web::PageShaderPackage::getIndexFile(core::EnumNames<gpu::Api>::name(api)), {}));
}

} // namespace haylen::platform
