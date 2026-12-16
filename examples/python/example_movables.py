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
Movables example: query and deflect the control surfaces of a CPACS file
and export the deflected configuration.

usage: python example_movables.py [movables-tutorial.cpacs.xml]

See the chapter "Modeling movables" of the TiGL documentation.
"""

import sys

from tigl3.tigl3wrapper import Tigl3
from tixi3.tixi3wrapper import Tixi3


def main(filename):
    tixi = Tixi3()
    tixi.open(filename)

    tigl = Tigl3()
    tigl.open(tixi, "")

    # 1. list all movables: they are stored per wing component segment.
    #    The number of trailing/leading edge devices and spoilers is read with
    #    TiXI, since tiglGetControlSurfaceCount only returns their sum.
    movables = []
    for iwing in range(1, tigl.getWingCount() + 1):
        wing_uid = tigl.wingGetUID(iwing)
        for ics in range(1, tigl.wingGetComponentSegmentCount(iwing) + 1):
            cs_uid = tigl.wingGetComponentSegmentUID(iwing, ics)
            cs_xpath = tixi.uIDGetXPath(cs_uid)
            for kind, get_uid in (("trailingEdgeDevice", tigl.getTrailingEdgeDeviceUID),
                                  ("leadingEdgeDevice", tigl.getLeadingEdgeDeviceUID),
                                  ("spoiler", tigl.getSpoilerUID)):
                xpath = cs_xpath + "/controlSurfaces/" + kind + "s"
                if not tixi.checkElement(xpath):
                    continue
                for idev in range(1, tixi.getNamedChildrenCount(xpath, kind) + 1):
                    uid = get_uid(cs_uid, idev)
                    pmin = tigl.controlSurfaceGetMinimumControlParameter(uid)
                    pmax = tigl.controlSurfaceGetMaximumControlParameter(uid)
                    print("%-10s %-12s %-20s controlParameter in [%g, %g]"
                          % (wing_uid, uid, kind, pmin, pmax))
                    movables.append(uid)

    # 2. deflect: values outside [min, max] are clamped to the range
    tigl.controlSurfaceSetControlParameter("Slat", 1.0)
    tigl.controlSurfaceSetControlParameter("FowlerFlap", 0.5)
    tigl.controlSurfaceSetControlParameter("Spoiler", 1.0)
    tigl.controlSurfaceSetControlParameter("Aileron", -1.0)
    tigl.controlSurfaceSetControlParameter("Rudder", 5.0)  # clamped to 1.0

    for uid in movables:
        print("%-12s current controlParameter = %g" % (uid, tigl.controlSurfaceGetControlParameter(uid)))

    # 3. export: wings whose movables were deflected are exported with
    #    cut-outs and the deflected devices
    tigl.exportConfiguration("movables_deflected.stp", False, 0.01)
    print("Exported deflected configuration to movables_deflected.stp")

    tigl.close()
    tixi.close()


if __name__ == "__main__":
    main(sys.argv[1] if len(sys.argv) > 1 else "movables-tutorial.cpacs.xml")
