#pragma once
/*
 * Copyright (C) 2026 German Aerospace Center (DLR/SC)
 *
 * Created: 2026 Jan Kleinert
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

#include "generated/CPACSControlSurfaceBorderSpoiler.h"
#include "CTiglControlSurfaceBorderCoordinateSystem.h"
#include "CCPACSWingComponentSegment.h"
#include "PNamedShape.h"

#include <TopoDS_Wire.hxx>

namespace tigl
{

/**
 * @brief Inner or outer border of a spoiler.
 *
 * The border defines a wedge below the upper skin of the parent component segment:
 *  - its upper side is the upper skin between xsiLE and xsiTE,
 *  - its front face drops from the upper skin at xsiLE to relHeightLE,
 *  - its lower side runs straight from that point to the upper skin at xsiTE.
 *
 * The border coordinate system runs from (etaLE, xsiLE) to (etaTE, xsiTE), i.e. from the
 * leading edge to the trailing edge of the spoiler.
 *
 * Instead of relHeightLE, CPACS allows an airfoil, which is placed into the border plane
 * like the airfoil of a trailing edge device. A leadingEdgeShape is not supported for
 * spoilers: TiGL logs an error and builds the wedge instead.
 */
class CCPACSControlSurfaceBorderSpoiler : public generated::CPACSControlSurfaceBorderSpoiler
{
public:
    /**
     * Value of relHeightLE that TiGL uses when the border does not define it.
     *
     * CPACS documents no default. 0.5 is the largest value that keeps hinge points with
     * hingeRelHeight = 0.5 at hingeXsi = xsiLE (as in the D150 test data) on the spoiler.
     */
    static constexpr double DefaultRelHeightLE = 0.5;

    TIGL_EXPORT CCPACSControlSurfaceBorderSpoiler(CCPACSControlSurfaceOuterShapeSpoiler* parent,
                                                  CTiglUIDManager* uidMgr);

    TIGL_EXPORT void ReadCPACS(const TixiDocumentHandle& tixiHandle, const std::string& xpath) override;

    /**
     * Returns the wire of the border in the border plane.
     *
     * @param wingShape Clean shape of the wing
     * @param upDir Up direction of the component segment
     * @param useAirfoil If true, returns the airfoil wire (requires HasAirfoil()). Otherwise
     * returns a wire, that leaves the wedge when its loft is intersected with the wing.
     */
    TIGL_EXPORT TopoDS_Wire GetWire(PNamedShape wingShape, gp_Vec upDir, bool useAirfoil) const;

    /// Returns the border coordinate system from (etaLE, xsiLE) to (etaTE, xsiTE)
    TIGL_EXPORT CTiglControlSurfaceBorderCoordinateSystem GetCoordinateSystem(gp_Vec upDir) const;

    /// Returns relHeightLE, or DefaultRelHeightLE if it is not defined
    TIGL_EXPORT double GetRelHeightLEOrDefault() const;

    /// True, if the border shape is given by an airfoil
    TIGL_EXPORT bool HasAirfoil() const;

    TIGL_EXPORT double getEtaLE() const;
    TIGL_EXPORT double getEtaTE() const;
    TIGL_EXPORT double getXsiLE() const;
    TIGL_EXPORT double getXsiTE() const;

private:
    const CTiglUIDManager& uidMgr() const;
    TopoDS_Wire GetAirfoilWire(const CTiglControlSurfaceBorderCoordinateSystem& coords) const;
};

TIGL_EXPORT const CCPACSWingComponentSegment& ComponentSegment(const CCPACSControlSurfaceBorderSpoiler&);

} // namespace tigl
