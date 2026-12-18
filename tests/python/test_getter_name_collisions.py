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

"""
Some classes have a helper getter like getXsiLE() next to a generated getter like GetXsiLE().
SWIG renames both to get_xsi_le, which used to hide the generated getter. The helper keeps the
snake case name, the generated getter is available under a new name.
"""

import unittest

from tigl3.tigl3wrapper import *
from tixi3.tixi3wrapper import *
from tigl3 import configuration


class GetterNameCollisionTest(unittest.TestCase):

    def open(self, filename, config_uid):
        self.tixi = Tixi3()
        self.tigl = Tigl3()
        self.assertIsNone(self.tixi.open(filename))
        self.assertIsNone(self.tigl.open(self.tixi, config_uid))
        mgr = configuration.CCPACSConfigurationManager.get_instance()
        return mgr.get_configuration(self.tigl._handle.value)

    def tearDown(self):
        self.tigl.close()
        self.tixi.close()

    def check_iso_lines(self, border, names):
        for name in names:
            helper = getattr(border, "get_" + name)()
            iso_line = getattr(border, "get_" + name + "_iso_line")()
            self.assertIsInstance(helper, float)
            value = iso_line.get_eta() if name.startswith("eta") else iso_line.get_xsi()
            self.assertAlmostEqual(helper, value)
            self.assertTrue(iso_line.get_reference_uid())

    def test_control_surface_borders(self):
        config = self.open("TestData/CPACS_30_aircraft_flaps.xml", "D150_VAMP")
        control_surfaces = config.get_wing(1).get_component_segment("D150_VAMP_W1_CompSeg1").get_control_surfaces()

        ted = control_surfaces.get_trailing_edge_devices().get_trailing_edge_device(1)
        self.check_iso_lines(ted.get_outer_shape().get_inner_border(), ["eta_le", "eta_te", "xsi_le"])

        led = control_surfaces.get_leading_edge_devices().get_leading_edge_device(1)
        self.check_iso_lines(led.get_outer_shape().get_inner_border(), ["eta_le", "eta_te"])

        spoiler = control_surfaces.get_spoilers().get_spoiler(1)
        self.check_iso_lines(spoiler.get_outer_shape().get_inner_border(), ["eta_le", "eta_te", "xsi_le", "xsi_te"])

    def test_transformation(self):
        config = self.open("TestData/simpletest.cpacs.xml", "")
        transformation = config.get_wing(1).get_transformation()

        # the helpers return a CTiglPoint
        rotation = transformation.get_rotation()
        scaling = transformation.get_scaling()

        # the generated getters return the CPACS point
        rotation_point = transformation.get_rotation_point()
        scaling_point = transformation.get_scaling_point()
        self.assertIsNotNone(rotation_point)
        self.assertIsNotNone(scaling_point)
        self.assertAlmostEqual(rotation.x, rotation_point.get_x())
        self.assertAlmostEqual(rotation.z, rotation_point.get_z())
        self.assertAlmostEqual(scaling.y, scaling_point.get_y())
        self.assertTrue(rotation_point.get_uid())


if __name__ == "__main__":
    unittest.main()
