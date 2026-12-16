#pragma once
/*
 * Copyright (C) 2025 German Aerospace Center (DLR/SC)
 *
 * Created: 2025 Ole Albers <ole.albers@dlr.de>
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#include "CCPACSWingComponentSegment.h"
#include "CTiglControlSurfaceBorderCoordinateSystem.h"
#include "PNamedShape.h"
#include "generated/CPACSControlSurfaceBorderLeadingEdge.h"
#include <TopoDS_Wire.hxx>

namespace tigl
{

class CCPACSControlSurfaceBorderLeadingEdge : public generated::CPACSControlSurfaceBorderLeadingEdge
{
public:
    TIGL_EXPORT CCPACSControlSurfaceBorderLeadingEdge(CCPACSControlSurfaceOuterShapeLeadingEdge* parent,
                                                      CTiglUIDManager* uidMgr);

    TIGL_EXPORT TopoDS_Wire GetWire(PNamedShape wingShape, gp_Vec upDir) const;

    TIGL_EXPORT CTiglControlSurfaceBorderCoordinateSystem GetCoordinateSystem(gp_Vec upDir) const;

    enum class ShapeType
    {
        SIMPLE   = 0,
        LE_SHAPE = 1,
        AIRFOIL  = 2
    };

    TIGL_EXPORT ShapeType GetShapeType() const;

    // TODO: Rename
    TIGL_EXPORT double getEtaTE() const;
    TIGL_EXPORT double getEtaLE() const;
    TIGL_EXPORT double getXsiLE() const;
    TIGL_EXPORT double getXsiTE() const;

    /// Relative chordwise position of the upper trailing edge point of the device (xsiTEUpper or xsiTE)
    TIGL_EXPORT double getXsiTEUpper() const;
    /// Relative chordwise position of the lower trailing edge point of the device (xsiTELower or xsiTE)
    TIGL_EXPORT double getXsiTELower() const;

    /**
     * @brief Converts a relative chordwise position of the parent (xsi=0 at the leading edge
     * of the wing, xsi=1 at its trailing edge) into the chordwise coordinate used by
     * CControlSurfaceBorderBuilder for this border (xsi=1 at the leading edge of the wing,
     * xsi=0 at the trailing edge of the device, i.e. at getXsiTE()).
     */
    TIGL_EXPORT double toBorderXsi(double parentXsi) const;

    /**
     * @brief Like toBorderXsi, but for a point of the device's inner contour, i.e. innerShape's xsiTE or the
     * xsi of a wing cut-out's cutOutProfileControlPoint.
     *
     * Such a point is relative to the chord of the parent and must lie between the leading edge of the wing and
     * the trailing edge of the device (0 < parentXsi <= getXsiTE()). Otherwise, a CTiglError is thrown. Values
     * outside this range typically come from files written for TiGL 3.5.0 and earlier, which interpreted them
     * relative to the device; the error message suggests the converted value.
     *
     * @param parentXsi   Relative chordwise position of the point w.r.t. the chord of the parent
     * @param elementName Name of the CPACS element, used in the error message
     */
    TIGL_EXPORT double innerPointToBorderXsi(double parentXsi, const std::string& elementName) const;

private:
    const CTiglUIDManager& uidMgr() const;
    TopoDS_Wire GetAirfoilWire(CTiglControlSurfaceBorderCoordinateSystem& coords) const;
};

TIGL_EXPORT const CCPACSWingComponentSegment& ComponentSegment(const CCPACSControlSurfaceBorderLeadingEdge&);

} // namespace tigl
