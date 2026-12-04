#############################################################################
# Copyright (C) 2026 German Aerospace Center (DLR/SC)
#
# Created: 2026 Jan Kleinert
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
# http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.
#############################################################################

import unittest

from tigl3.tigl3wrapper import *
from tixi3.tixi3wrapper import *
from tigl3 import configuration
from OCC.Core.gp import gp_Vec

SPOILER_UIDS = ["D150_VAMP_W1_CompSeg1_Spoiler%d" % i for i in range(4, 9)]


class SpoilerTest(unittest.TestCase):

    def setUp(self):
        self.tixi = Tixi3()
        self.tigl = Tigl3()
        self.assertIsNone(self.tixi.open("TestData/CPACS_30_aircraft_flaps.xml"))
        self.assertIsNone(self.tigl.open(self.tixi, "D150_VAMP"))

        mgr = configuration.CCPACSConfigurationManager.get_instance()
        self.config = mgr.get_configuration(self.tigl._handle.value)

    def tearDown(self):
        self.tigl.close()
        self.tixi.close()

    def test_api(self):
        self.assertEqual(11, self.tigl.getControlSurfaceCount("D150_VAMP_W1_CompSeg1"))
        for i, uid in enumerate(SPOILER_UIDS, start=1):
            self.assertEqual(uid, self.tigl.getSpoilerUID("D150_VAMP_W1_CompSeg1", i))
            self.assertEqual(TiglControlSurfaceType.SPOILER, self.tigl.getControlSurfaceType(uid))

    def test_navigate_to_spoiler(self):
        comp_seg = self.config.get_wing(1).get_component_segment("D150_VAMP_W1_CompSeg1")
        spoilers = comp_seg.get_control_surfaces().get_spoilers()
        self.assertTrue(bool(spoilers))
        self.assertEqual(5, spoilers.get_spoiler_count())

        spoiler = spoilers.get_spoiler(1)
        self.assertEqual(SPOILER_UIDS[0], spoiler.get_defaulted_uid())
        self.assertEqual("W1CS1SPO0", spoiler.get_short_name())

        border = spoiler.get_outer_shape().get_inner_border()
        self.assertAlmostEqual(0.762, border.get_xsi_le())
        self.assertAlmostEqual(0.5, border.get_rel_height_leor_default())

        # the same object is reachable through the UID manager
        same = self.config.get_uidmanager().get_geometric_component(SPOILER_UIDS[0])
        self.assertEqual(SPOILER_UIDS[0], same.get_defaulted_uid())

    def test_hinge_line(self):
        spoiler = self.config.get_uidmanager().get_geometric_component(SPOILER_UIDS[0])
        inner = spoiler.get_inner_hinge_point()
        outer = spoiler.get_outer_hinge_point()

        # the hinge line runs along the leading edge of the spoiler
        self.assertGreater(outer.Y(), inner.Y())

        # at full deflection (hingeLineRotation -50 degrees), the hinge points stay fixed
        spoiler.set_control_parameter(spoiler.get_max_control_parameter())
        trafo = spoiler.get_flap_transform()
        self.assertLess(inner.Transformed(trafo).Distance(inner), 1e-8)
        self.assertLess(outer.Transformed(trafo).Distance(outer), 1e-8)

        # a point 0.5 m behind the hinge line moves up by about 0.5 * sin(50 deg) = 0.38 m
        behind = inner.Translated(gp_Vec(0.5, 0., 0.))
        self.assertGreater(behind.Transformed(trafo).Z() - behind.Z(), 0.3)


if __name__ == "__main__":
    unittest.main()
