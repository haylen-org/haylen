#include "text/LanguageSegmentersService.hpp"

#include <format>
#include <memory>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/text/FontLibrary.hpp"
#include "text/ContractLanguageSegmenter.hpp"

namespace haylen::text {

HaylenHandle LanguageSegmentersService::add(LanguageSegmenterClient segmenter, HaylenOwner owner) {
    return handles.add(library.getTypesetter()->getSegmenters().add(std::make_shared<ContractLanguageSegmenter>(segmenter), lifetimes->toLifetime(owner)));
}

void LanguageSegmentersService::remove(HaylenHandle segmenter) {
    handles.remove(segmenter, std::format("The language segmenter {}", segmenter));
}

} // namespace haylen::text
