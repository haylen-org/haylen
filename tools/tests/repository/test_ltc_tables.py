import numpy

from haylen_art.ltc_tables import LtcTables


class LtcTablesTest:
    """The table of rectangle lights holds a fit of the reflection of GGX: every cell is finite, and where a plain cosine matches the reflection poorly, the distribution of a cell matches it far better and its share of light is the integral of the reflection. The last number of a cell is the share that a sheen sends toward the view, which shrinks as the view turns from grazing to head-on."""

    # The cells of a middle roughness at growing angles of the view, where the reflection leans and stretches away from a cosine.
    CELLS = ((24, 32), (40, 32), (56, 32), (40, 20))

    def test_every_cell_is_finite(self):
        table = LtcTables.decode(LtcTables.PATH.read_bytes())
        assert numpy.isfinite(table).all()

    def test_the_cells_match_the_reflection_far_better_than_a_cosine(self):
        table = LtcTables.decode(LtcTables.PATH.read_bytes())
        for angle_index, roughness_index in LtcTablesTest.CELLS:
            view = LtcTables.view(angle_index)
            alpha = LtcTables.alpha(roughness_index)
            norm, _, _ = LtcTables.averages(view, alpha)
            cell = table[angle_index, roughness_index]
            assert abs(cell[4] - norm) < 2e-3
            fitted = LtcTables.error(view, alpha, LtcTables.stored_matrix(cell), cell[4])
            cosine = LtcTables.error(view, alpha, numpy.eye(3), cell[4])
            assert fitted < 0.25 * cosine, (angle_index, roughness_index, fitted, cosine)

    def test_the_sheen_keeps_its_share_of_the_light_and_fades_toward_a_head_on_view(self):
        shares = LtcTables.decode(LtcTables.PATH.read_bytes())[:, :, 7]
        for angle_index, roughness_index in LtcTablesTest.CELLS:
            share = LtcTables.sheen(LtcTables.view(angle_index), roughness_index)
            assert abs(shares[angle_index, roughness_index] - share) < 1e-3, (angle_index, roughness_index)
        assert (shares >= 0.0).all()
        assert (shares <= 1.0).all()
        assert (shares[62, 8:] > shares[31, 8:]).all()
        assert (shares[31, 8:] > shares[0, 8:]).all()
