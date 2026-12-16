# Copyright (C) 2026 German Aerospace Center (DLR/SC)
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
#     http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.

"""
Movables example: position a movable from global coordinates.

The hinge line of the aileron of movables-tutorial.cpacs.xml is moved such that
it runs through two points given in global coordinates (e.g. taken from a CAD
model). CPACS describes movables in the relative coordinates (eta, xsi) of the
component segment, so the points are converted with
tiglWingComponentSegmentPointGetEtaXsi. The hinge points computed by TiGL are
checked with the hinge line getters of the internal python API.

usage: python example_movables_positioning.py [movables-tutorial.cpacs.xml]

See the chapter "Modeling movables" of the TiGL documentation.
"""

import sys

from tigl3.tigl3wrapper import Tigl3
from tixi3.tixi3wrapper import Tixi3
from tigl3.configuration import CCPACSConfigurationManager

WING = "MainWing"
COMPONENT_SEGMENT = "MainWing_CS"
DEVICE = "Aileron"

# the new hinge line in global coordinates (starboard side of the wing)
INNER_POINT = (4.45, 5.70, 0.38)
OUTER_POINT = (5.31, 8.41, 0.58)


def get_device(tigl, uid):
    """Returns the internal (C++) object of a trailing edge device"""
    config = CCPACSConfigurationManager.get_instance().get_configuration(tigl._handle.value)
    control_surfaces = config.get_wing(WING).get_component_segment(COMPONENT_SEGMENT).get_control_surfaces()
    return control_surfaces.get_trailing_edge_devices().get_trailing_edge_device(uid)


def reload(tigl, tixi):
    """Re-reads the configuration from the (modified) CPACS document"""
    tigl.close()
    tigl.open(tixi, "")


def hinge_points(tigl, uid):
    device = get_device(tigl, uid)
    return [(p.X(), p.Y(), p.Z()) for p in (device.get_inner_hinge_point(), device.get_outer_hinge_point())]


def sub(a, b):
    return [ai - bi for ai, bi in zip(a, b)]


def dot(a, b):
    return sum(ai * bi for ai, bi in zip(a, b))


def main(filename):
    tixi = Tixi3()
    tixi.open(filename)
    tigl = Tigl3()
    tigl.open(tixi, "")

    for side, hinge in zip(("inner", "outer"), hinge_points(tigl, DEVICE)):
        print("%s hinge point before: (%.4f, %.4f, %.4f)" % ((side,) + tuple(hinge)))

    # 1. convert the global points into eta/xsi coordinates of the component segment.
    #    errorDistance is the distance of the point from the chord face of the component segment,
    #    i.e. for a point inside the wing at most half of the local thickness
    xpath = tixi.uIDGetXPath(DEVICE)
    for side, point in (("inner", INNER_POINT), ("outer", OUTER_POINT)):
        eta, xsi, error_distance = tigl.wingComponentSegmentPointGetEtaXsi(COMPONENT_SEGMENT, *point)
        print("%s point: eta = %.4f, xsi = %.4f (distance from chord face: %.3f m)" % (side, eta, xsi, error_distance))

        # 2. the hinge points of a movable lie on its inner and outer border, so the eta value of
        #    the point defines the border. The leading edge of the aileron is put onto the hinge line.
        border = xpath + "/outerShape/%sBorder" % side
        tixi.updateDoubleElement(border + "/etaLE/eta", eta, "%.6f")
        tixi.updateDoubleElement(border + "/xsiLE/xsi", xsi, "%.6f")
        tixi.updateDoubleElement(xpath + "/path/%sHingePoint/hingeXsi" % side, xsi, "%.6f")

    # 3. the height of a hinge point is given relative to the wing's thickness. To compute it, ask
    #    TiGL where the hinge points are for hingeRelHeight = 0 (lower skin) and 1 (upper skin)
    skin = {}
    for rel_height in (0.0, 1.0):
        for side in ("inner", "outer"):
            tixi.updateDoubleElement(xpath + "/path/%sHingePoint/hingeRelHeight" % side, rel_height, "%g")
        reload(tigl, tixi)
        skin[rel_height] = hinge_points(tigl, DEVICE)

    for i, (side, point) in enumerate((("inner", INNER_POINT), ("outer", OUTER_POINT))):
        lower, upper = skin[0.0][i], skin[1.0][i]
        thickness = sub(upper, lower)
        rel_height = dot(sub(point, lower), thickness) / dot(thickness, thickness)
        print("%s point: hingeRelHeight = %.4f" % (side, rel_height))
        tixi.updateDoubleElement(xpath + "/path/%sHingePoint/hingeRelHeight" % side, rel_height, "%.6f")
    reload(tigl, tixi)

    # 4. check the result: the hinge points computed by TiGL must coincide with the given points
    for side, point, hinge in zip(("inner", "outer"), (INNER_POINT, OUTER_POINT), hinge_points(tigl, DEVICE)):
        deviation = dot(sub(hinge, point), sub(hinge, point)) ** 0.5
        print("%s hinge point: (%.4f, %.4f, %.4f), deviation from the given point: %.2e m"
              % ((side,) + tuple(hinge) + (deviation,)))

    # 5. deflect the repositioned aileron and save the modified CPACS file
    tigl.controlSurfaceSetControlParameter(DEVICE, 1.0)
    tigl.exportConfiguration("movables_positioned.stp", False, 0.01)
    tixi.save("movables_positioned.cpacs.xml")
    print("Saved movables_positioned.cpacs.xml and movables_positioned.stp")

    tigl.close()
    tixi.close()


if __name__ == "__main__":
    main(sys.argv[1] if len(sys.argv) > 1 else "movables-tutorial.cpacs.xml")
