#include "tweens/ContractMotion.hpp"

namespace haylen::tweens {

ContractMotion::~ContractMotion() {
    motion.release();
}

core::Variant ContractMotion::evaluate(const core::Variant& from, const core::Variant& to, float progress) const {
    return motion.evaluate(from, to, progress);
}

float ContractMotion::getDistance(const core::Variant& from, const core::Variant& to) const {
    return motion.getDistance(from, to);
}

} // namespace haylen::tweens
