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

#include "generated/CPACSSpoiler.h"
#include "generated/CPACSSpoilers.h"

#include "CTiglAbstractGeometricComponent.h"
#include "Cache.h"
#include "tigl.h"
#include <string>

namespace tigl
{

/**
 * @brief A spoiler of a wing component segment (CPACS spoilerType).
 *
 * The spoiler is a wedge below the upper skin between xsiLE and xsiTE of its borders
 * (see CCPACSControlSurfaceBorderSpoiler). It is deflected like a trailing edge device:
 * by the steps of its path, about the axis from the inner to the outer hinge point.
 * On a starboard wing, a negative hingeLineRotation lifts the trailing edge of the spoiler.
 *
 * Differences to trailing edge devices:
 *  - The cut-out in the wing is always the spoiler itself. A wingCutOut is ignored with a
 *    warning, since its skin cut-outs describe the wing structure, not the outer shape.
 *  - CPACS forbids innerHingeTranslation/outerHingeTranslation in the steps of a spoiler.
 *    If they are non-zero anyway, TiGL applies them and logs a warning.
 *  - The spoiler is not subtracted from the flap behind it. If both overlap, the flap
 *    should get a leadingEdgeShape that leaves room for the spoiler.
 */
class CCPACSSpoiler : public generated::CPACSSpoiler, public CTiglAbstractGeometricComponent
{
public:
    TIGL_EXPORT CCPACSSpoiler(CCPACSSpoilers* parent, CTiglUIDManager* uidMgr);

    TIGL_EXPORT void ReadCPACS(const TixiDocumentHandle& tixiHandle, const std::string& xpath) override;

    TIGL_EXPORT std::string GetShortName() const;

    /**
     * @brief Returns the inner point of the hinge line in global coordinates.
     *
     * The hinge line refers to the undeflected device, i.e. it does not depend
     * on the current control parameter.
     */
    TIGL_EXPORT gp_Pnt GetInnerHingePoint() const;

    /**
     * @brief Returns the outer point of the hinge line in global coordinates.
     *
     * The hinge line refers to the undeflected device, i.e. it does not depend
     * on the current control parameter.
     */
    TIGL_EXPORT gp_Pnt GetOuterHingePoint() const;

    // Returns the flap transformation based on the current control parameter
    TIGL_EXPORT gp_Trsf GetFlapTransform() const;

    TIGL_EXPORT double GetMinControlParameter() const;
    TIGL_EXPORT double GetMaxControlParameter() const;

    // Get and set the current control parameter
    TIGL_EXPORT double GetControlParameter() const;
    TIGL_EXPORT void SetControlParameter(const double deflect);

    TIGL_EXPORT PNamedShape GetCutOutShape(void) const;
    TIGL_EXPORT PNamedShape GetFlapShape() const;
    TIGL_EXPORT PNamedShape GetTransformedFlapShape() const;
    TIGL_EXPORT gp_Vec GetNormalOfControlSurfaceDevice() const;

    TIGL_EXPORT TiglControlSurfaceType GetType() const;

    // Interface functions from CTiglAbstractGeometricComponent
    TIGL_EXPORT std::string GetDefaultedUID() const override;
    TIGL_EXPORT TiglGeometricComponentType GetComponentType() const override;
    TIGL_EXPORT TiglGeometricComponentIntent GetComponentIntent() const override;
    
    TIGL_EXPORT TiglSymmetryAxis GetSymmetryAxis() const override;

private:
    struct HingePoints {
        gp_Pnt inner;
        gp_Pnt outer;
    };

    Cache<HingePoints, CCPACSSpoiler> m_hingePoints;
    Cache<PNamedShape, CCPACSSpoiler> m_cutoutShape;
    Cache<PNamedShape, CCPACSSpoiler> m_flapShape;
    TiglControlSurfaceType m_type;
    double m_currentControlParam;

    PNamedShape BuildLoft() const override;
    void ComputeHingePoints(HingePoints&) const;
    void ComputeCutoutShape(PNamedShape&) const;
    void ComputeFlapShape(PNamedShape&) const;
    void Invalidate();

    const CCPACSWing& Wing() const;
    CCPACSWing& Wing();
};

TIGL_EXPORT const CCPACSWingComponentSegment& ComponentSegment(const CCPACSSpoiler&);
TIGL_EXPORT CCPACSWingComponentSegment& ComponentSegment(CCPACSSpoiler&);

} // namespace tigl
