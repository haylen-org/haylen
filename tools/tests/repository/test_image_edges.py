from haylen_art.image_edges import ImageEdges


class ImageEdgeTest:
    """Every image of the samples and the templates has clean edges, without the magenta it was painted on and without jagged outlines."""

    def test_every_image_of_the_samples_and_templates_has_clean_edges(self):
        assert ImageEdges.check() == []
