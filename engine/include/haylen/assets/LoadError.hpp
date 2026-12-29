#pragma once

#include <array>
#include <stdexcept>
#include <string>

#include "haylen/core/EnumNames.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Failure.hpp"
#include "haylen/core/FailureSource.hpp"

namespace haylen::assets {

// Why an asset did not load: the reason that code acts on, and a sentence for the person that names the asset and says what to do.
class LoadError final : public std::runtime_error, public core::FailureSource {
  public:
    enum class Problem {
        // No asset type has the name, or none handles the extension of the file.
        UnknownType,
        // The type makes another kind of object than the one that the load asked for.
        OtherKind,
        // The options do not fit the type.
        Options,
        // The package has no file at the path.
        NotFound,
        // The file downloads when the app asks for it, which a synchronous load never waits for.
        NotLocal,
        // The file could not come down to the device.
        Download,
        // The file holds no asset of the type, such as a damaged image or a file of another format.
        Unreadable,
        // The asset could not be made from its file, such as a texture that the graphics device refused.
        Creation,
        // The type was removed before the asset finished loading.
        TypeRemoved,
        // The cancellation of the load ended before the asset finished loading.
        Cancelled,
    };

    LoadError(Problem reason, const std::string& message);

    [[nodiscard]] Problem getProblem() const noexcept {
        return problem;
    }

    // The failure whose code is the name of the problem, such as `notLocal`.
    [[nodiscard]] core::Failure getFailure() const override;

  private:
    Problem problem;
};

} // namespace haylen::assets

namespace haylen::core {

template <> struct EnumNames<haylen::assets::LoadError::Problem> : EnumTable<haylen::assets::LoadError::Problem> {
    static constexpr std::array<Entry, 10> kNames{{{"unknownType", Value::UnknownType}, {"otherKind", Value::OtherKind}, {"options", Value::Options}, {"notFound", Value::NotFound}, {"notLocal", Value::NotLocal}, {"download", Value::Download}, {"unreadable", Value::Unreadable}, {"creation", Value::Creation}, {"typeRemoved", Value::TypeRemoved}, {"cancelled", Value::Cancelled}}};
};

} // namespace haylen::core
