#include "haylen/core/Uuid.hpp"

#include "varn/crypto/CryptoPrimitives.h"

namespace haylen::core {

std::string Uuid::makeV4() {
    return varn::crypto::CryptoPrimitives::uuidV4();
}

std::string Uuid::makeV7() {
    return varn::crypto::CryptoPrimitives::uuidV7();
}

} // namespace haylen::core
