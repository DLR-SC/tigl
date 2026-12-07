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

#include "CCPACSSpoiler.h"
#include "generated/CPACSControlSurfacePath.h"
#include "generated/CPACSControlSurfaceStep.h"
#include "CTiglControlSurfaceTransformation.h"
#include "CTiglFusePlane.h"
#include "ControlSurfaceDeviceHelper.h"
#include "generated/CPACSControlSurfaceHingePoint.h"
#include "CCPACSControlSurfaceSteps.h"
#include "CTiglError.h"
#include "CTiglLogging.h"

#include "tiglcommonfunctions.h"
#include "tiglmathfunctions.h"
#include "tigletaxsifunctions.h"

// TODO: Replace by TiGL function
#include <BRepBuilderAPI_Transform.hxx>

namespace tigl
{

CCPACSSpoiler::CCPACSSpoiler(CCPACSSpoilers* parent, CTiglUIDManager* uidMgr)
    : generated::CPACSSpoiler(parent, uidMgr)
    , CTiglAbstractGeometricComponent()
    , m_hingePoints(*this, &CCPACSSpoiler::ComputeHingePoints)
    , m_cutoutShape(*this, &CCPACSSpoiler::ComputeCutoutShape)
    , m_flapShape(*this, &CCPACSSpoiler::ComputeFlapShape)
    , m_type(SPOILER)
{
}

void CCPACSSpoiler::ReadCPACS(const TixiDocumentHandle& tixiHandle, const std::string& xpath)
{
    CPACSSpoiler::ReadCPACS(tixiHandle, xpath);

    if (GetWingCutOut()) {
        LOG(WARNING) << "Spoiler " << GetUID() << " defines a wingCutOut, which TiGL ignores for spoilers. "
                     << "The spoiler itself is cut out of the wing.";
    }

    bool hasHingeTranslation = false;
    for (const auto& step : GetPath().GetSteps().GetSteps()) {
        const auto& inner = step->GetInnerHingeTranslation();
        const auto& outer = step->GetOuterHingeTranslation();
        if (inner && (inner->GetX().value_or(0.) != 0. || inner->GetY().value_or(0.) != 0. ||
                      inner->GetZ().value_or(0.) != 0.)) {
            hasHingeTranslation = true;
        }
        if (outer && (outer->GetX() != 0. || outer->GetZ() != 0.)) {
            hasHingeTranslation = true;
        }
    }
    if (hasHingeTranslation) {
        LOG(WARNING) << "Spoiler " << GetUID() << " uses innerHingeTranslation or outerHingeTranslation, "
                     << "which CPACS does not allow for spoilers. TiGL applies them anyway.";
    }

    m_currentControlParam = Clamp(0., GetMinControlParameter(), GetMaxControlParameter());
}

// get short name for loft
std::string CCPACSSpoiler::GetShortName() const
{
    const CCPACSSpoilers* devices = GetParent();

    std::string tmp = devices->GetParent()->GetParent()->GetShortName();

    size_t idx = IndexFromUid(devices->GetSpoilers(), GetUID());
    if (idx < devices->GetSpoilers().size()) {
        std::stringstream shortName;
        if (m_type == SPOILER) {
            shortName << tmp << "SPO" << idx;
        }
        return shortName.str();
    }
    else {
        return "UNKNOWN";
    }
}

gp_Pnt CCPACSSpoiler::GetInnerHingePoint() const
{
    return Wing().GetTransformation().getTransformationMatrix().Transform(m_hingePoints->inner);
}

gp_Pnt CCPACSSpoiler::GetOuterHingePoint() const
{
    return Wing().GetTransformation().getTransformationMatrix().Transform(m_hingePoints->outer);
}

gp_Trsf CCPACSSpoiler::GetFlapTransform() const
{
    return GetPath().GetSteps().GetTransformation(m_currentControlParam, GetInnerHingePoint(), GetOuterHingePoint());
}

double CCPACSSpoiler::GetMinControlParameter() const
{
    const auto& steps = GetPath().GetSteps().GetSteps();
    if (steps.empty()) {
        throw CTiglError("Spoiler " + GetUID() + " has no steps in its path.");
    }
    return steps.front()->GetControlParameter();
}

double CCPACSSpoiler::GetMaxControlParameter() const
{
    const auto& steps = GetPath().GetSteps().GetSteps();
    if (steps.empty()) {
        throw CTiglError("Spoiler " + GetUID() + " has no steps in its path.");
    }
    return steps.back()->GetControlParameter();
}

double CCPACSSpoiler::GetControlParameter() const
{
    return m_currentControlParam;
}

void CCPACSSpoiler::SetControlParameter(const double param)
{
    // clamp currentControlParam to minimum and maximum values
    double new_param = Clamp(param, GetMinControlParameter(), GetMaxControlParameter());

    if (fabs(new_param - m_currentControlParam) > 1e-6) {
        m_currentControlParam = new_param;
        // make sure the wing gets relofted with flaps
        Invalidate();
    }
}

void CCPACSSpoiler::Invalidate()
{
    CCPACSWing& wing = Wing();
    wing.SetBuildFlaps(true);
    wing.GetConfiguration().AircraftFusingAlgo()->Invalidate();
}

const CCPACSWingComponentSegment& ComponentSegment(const CCPACSSpoiler& self)
{
    return *self.GetParent()->GetParent()->GetParent();
}

CCPACSWingComponentSegment& ComponentSegment(CCPACSSpoiler& self)
{
    return const_cast<CCPACSWingComponentSegment&>(ComponentSegment(const_cast<const CCPACSSpoiler&>(self)));
}

const CCPACSWing& CCPACSSpoiler::Wing() const
{
    return *ComponentSegment(*this).GetParent()->GetParent();
}

CCPACSWing& CCPACSSpoiler::Wing()
{
    return const_cast<CCPACSWing&>(const_cast<const CCPACSSpoiler*>(this)->Wing());
}

void CCPACSSpoiler::ComputeHingePoints(CCPACSSpoiler::HingePoints& hingePoints) const
{
   
    hingePoints.inner = ControlSurfaceDeviceHelper::calc_hinge_point(
        GetPath().GetInnerHingePoint(), 
        GetOuterShape().GetInnerBorder().GetEtaLE(),
        ComponentSegment(*this),
        m_uidMgr,
        "inner"
    );
    hingePoints.outer = ControlSurfaceDeviceHelper::calc_hinge_point(
        GetPath().GetOuterHingePoint(),  
        GetOuterShape().GetOuterBorder().GetEtaLE(),
        ComponentSegment(*this),
        m_uidMgr,
        "outer"
    );
}

void CCPACSSpoiler::ComputeCutoutShape(PNamedShape& shape) const
{
    // A wingCutOut is ignored for spoilers, see ReadCPACS
    shape = GetOuterShape().CutoutShape(Wing().GetWingCleanShape(), GetNormalOfControlSurfaceDevice());
}

void CCPACSSpoiler::ComputeFlapShape(PNamedShape& shape) const
{
    shape = GetOuterShape().GetLoft(Wing().GetWingCleanShape(), GetNormalOfControlSurfaceDevice());
    shape->SetName(GetUID().c_str());
}

gp_Vec CCPACSSpoiler::GetNormalOfControlSurfaceDevice() const
{
    return ControlSurfaceDeviceHelper::GetNormalOfControlSurfaceDevice(ComponentSegment(*this));
}

TiglControlSurfaceType CCPACSSpoiler::GetType() const
{
    return m_type;
}

std::string CCPACSSpoiler::GetDefaultedUID() const
{
    return GetUID();
}

TiglGeometricComponentType CCPACSSpoiler::GetComponentType() const
{
    return TIGL_COMPONENT_CONTROL_SURFACE_DEVICE;
}

TiglGeometricComponentIntent CCPACSSpoiler::GetComponentIntent() const
{
    return TIGL_INTENT_OUTER_AERO_SURFACE | TIGL_INTENT_PHYSICAL;
}

// Use symmetry from the parent wing
TiglSymmetryAxis CCPACSSpoiler::GetSymmetryAxis() const
{
    return Wing().GetSymmetryAxis();
}

PNamedShape CCPACSSpoiler::GetCutOutShape(void) const
{
    return *m_cutoutShape;
}

PNamedShape CCPACSSpoiler::GetFlapShape() const
{
    return *m_flapShape;
}

PNamedShape CCPACSSpoiler::GetTransformedFlapShape() const
{
    return ControlSurfaceDeviceHelper::GetTransformedFlapShape(GetFlapShape()->DeepCopy(), GetFlapTransform());
}

PNamedShape CCPACSSpoiler::BuildLoft() const
{
    return GetFlapShape();
}

} // namespace tigl
