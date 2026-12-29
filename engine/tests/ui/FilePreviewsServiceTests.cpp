#include <gtest/gtest.h>

#include "haylen/core/Engine.hpp"
#include "haylen/ui/ComponentRegistry.hpp"
#include "haylen/ui/Ui.hpp"
#include "haylen/ui/tools/FilePreviews.hpp"
#include "support/StudioFixture.hpp"

namespace haylen::ui {

class FilePreviewsServiceTest : public ::testing::Test {
  protected:
    test::StudioFixture fixture;
};

TEST_F(FilePreviewsServiceTest, ShowsTheFilesOfATypeWithTheViewOfAPluginInCWhileItsOwnerLasts) {
    const FilePreviews& previews = fixture.engine().getService<Ui>().getComponents().getFilePreviews();
    const FilePreviews::View* view = previews.find("video");
    ASSERT_NE(view, nullptr);
    EXPECT_EQ(view->kind, "label");
    EXPECT_EQ(view->property, "text");

    fixture.retire();
    view = previews.find("video");
    ASSERT_NE(view, nullptr);
    EXPECT_EQ(view->kind, "haylen.videoView");
}

} // namespace haylen::ui
