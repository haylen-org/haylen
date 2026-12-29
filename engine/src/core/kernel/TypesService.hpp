#pragma once

#include <array>
#include <cstdint>
#include <deque>
#include <span>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "haylen/core/TypeAccessorsClient.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/core/TypesProvider.hpp"
#include "haylen/core/Variant.hpp"

namespace haylen::core {

class TypeRegistry;

// The provider of `haylen.core.Types` for one engine, which registers the types of plugins in the type registry of the engine with readers, writers and methods that call their accessors, so the inspector, tweens and scripts reach them as they reach the types of the engine, and reads and writes the properties of any registered type for plugins.
class TypesService final : public TypesProvider {
  public:
    explicit TypesService(TypeRegistry& engineTypes) noexcept : types(engineTypes) {}

    [[nodiscard]] std::uint32_t add(const TypesClient::Definition& definition, TypeAccessorsClient accessors) override;
    [[nodiscard]] std::uint32_t find(std::string_view name) override;
    [[nodiscard]] TypesClient::Description describe(std::uint32_t type) override;
    [[nodiscard]] std::uint32_t findProperty(std::uint32_t type, std::string_view name) override;
    [[nodiscard]] std::uint32_t findMethod(std::uint32_t type, std::string_view name) override;
    [[nodiscard]] const Variant& read(HaylenInstance target, std::uint32_t property) override;
    void write(HaylenInstance target, std::uint32_t property, const Variant& value) override;
    [[nodiscard]] const Variant& invoke(HaylenInstance target, std::uint32_t method, std::span<const HaylenVariant> arguments) override;

  private:
    // The kind of the values of a property by the place of its kind in the contract.
    static constexpr std::array<Variant::Kind, 13> kKinds{Variant::Kind::Boolean, Variant::Kind::Integer, Variant::Kind::Number, Variant::Kind::String, Variant::Kind::Vec2, Variant::Kind::Vec3, Variant::Kind::Vec4, Variant::Kind::Quat, Variant::Kind::Color, Variant::Kind::List, Variant::Kind::Map, Variant::Kind::Dvec3, Variant::Kind::Object};

    // The accessors of a type that a plugin registered, the registry that holds it, the id of the type and the place of one of its properties or methods, which the readers, writers and methods of its descriptor receive as their context.
    struct Accessor {
        HaylenObject accessors{};
        const TypeRegistry* registry = nullptr;
        std::uint32_t type = 0;
        std::uint32_t index = 0;
    };

    // The lists of one described property, which its struct of the contract points into.
    struct PropertyLists {
        std::vector<std::uint32_t> marks;
        std::vector<HaylenCoreTypesEnumValue> enumValues;
        std::vector<HaylenString> choices;
    };

    [[nodiscard]] static Variant readEntry(const void* context, const void* object);
    static void writeEntry(const void* context, void* object, const Variant& value);
    [[nodiscard]] static Variant invokeEntry(const void* context, void* object, std::span<const Variant> arguments);
    [[nodiscard]] static bool validityEntry(const void* context, const void* object);

    // Returns the value with both names of the type of its object, which must still be usable, and any other value as it is.
    [[nodiscard]] static Variant admit(const TypeRegistry& registry, Variant value);
    [[nodiscard]] static const TypeRegistry& getRegistry(const void* context) noexcept;
    [[nodiscard]] static TypeAccessorsClient toClient(const void* context) noexcept;
    [[nodiscard]] static HaylenInstance toInstance(const void* context, const void* object) noexcept;
    [[nodiscard]] TypeDescriptor::Property makeProperty(const TypesClient::Property& property, Accessor place);
    [[nodiscard]] HaylenCoreTypesPropertyDescription describeProperty(const TypeDescriptor::Property& property, PropertyLists& lists) const;
    [[nodiscard]] static TypesClient::Kind toContract(Variant::Kind kind);
    [[nodiscard]] static std::vector<std::uint32_t> toMarks(const TypeDescriptor::Flags& flags);
    [[nodiscard]] const TypeDescriptor& requireType(std::uint32_t type) const;
    [[nodiscard]] const TypeDescriptor& requireInstance(HaylenInstance target, const TypeDescriptor& owner) const;
    static void requireUsable(const TypeDescriptor& type, const void* object);

    TypeRegistry& types;
    std::deque<Accessor> accessors;
    std::vector<const TypeDescriptor::Property*> properties;
    std::unordered_map<const TypeDescriptor::Property*, std::uint32_t> propertyIds;
    std::vector<const TypeDescriptor::Method*> methods;
    std::unordered_map<const TypeDescriptor::Method*, std::uint32_t> methodIds;
    std::vector<HaylenCoreTypesPropertyDescription> describedProperties;
    std::vector<PropertyLists> describedLists;
    std::vector<HaylenCoreTypesMethod> describedMethods;
    std::vector<Variant> given;
    Variant result;
};

} // namespace haylen::core
