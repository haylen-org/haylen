#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

#include "haylen/core/TypeBuilder.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "ui/components/collections/GridCollection.hpp"

namespace haylen::ui {

// Rows of values under a header of columns, on the core of a collection, so a grid of a hundred thousand rows costs about what a grid of a hundred does. The app gives it the items of its list as it gives a collection, and each column shows the value of its key in each item. A press on the title of a sortable column reports the order the person asks for, which the app makes by ordering its list, and the header shows the order the app sets.
class DataGrid final : public GridCollection {
  public:
    // The column whose title the person pressed, by its key, and whether the rows go from the highest value down.
    struct Sorted {
        static constexpr std::string_view kName = "sort";

        std::string column;
        bool descending = false;

        static void describe(core::TypeBuilder<Sorted>& type) {
            type.name("DataGridSorted").category(core::TypeDescriptor::Category::Event).field<&Sorted::column>("column").field<&Sorted::descending>("descending");
        }
    };

    DataGrid();

    static void describe(KindBuilder<DataGrid>& builder);

  protected:
    void completeProperties(const PropertyReader& reader) override;
    [[nodiscard]] std::optional<Sort> getSort() const override;
    void sortBy(Context& context, std::size_t column) override;

  private:
    std::string sortColumn;
    bool sortDescending = false;
};

} // namespace haylen::ui
