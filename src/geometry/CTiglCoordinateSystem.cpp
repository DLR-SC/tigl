/*
* Copyright (C) 2026 German Aerospace Center (DLR/SC)
*
* Created: 2026-12-28 Marko Alder <marko.alder@dlr.de>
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
#include "CTiglCoordinateSystem.h"
#include "CTiglUIDManager.h"
#include "CCPACSDuct.h"
#include "CCPACSEnginePylon.h"
#include "CCPACSFuselage.h"
#include "CCPACSFuselageSection.h"
#include "CCPACSFuselageSectionElement.h"
#include "CCPACSFuselageSectionElements.h"
#include "CCPACSFuselageSections.h"
#include "CCPACSWing.h"
#include "CCPACSWingSection.h"
#include "CCPACSWingSectionElement.h"
#include "CCPACSWingSectionElements.h"
#include "CCPACSWingSections.h"

namespace tigl
{
namespace
{
    // The matrix on the right is applied first.
    template <class Component, class Section>
    CTiglTransformation SectionInComponent(Component& component, const Section& section)
    {
        CTiglTransformation positioning; // identity
        if (component.GetPositionings()) {
            positioning = component.GetPositionings()->GetPositioningTransformation(section.GetUID());
        }
        return component.GetTransformationMatrix() * positioning * section.GetSectionTransformation();
    }

    CTiglTransformation SectionToGlobal(CCPACSWingSection& section)
    {
        CCPACSWingSections& sections = *section.GetParent();
        if (sections.IsParent<CCPACSWing>()) {
            return SectionInComponent(*sections.GetParent<CCPACSWing>(), section);
        }
        return SectionInComponent(*sections.GetParent<CCPACSEnginePylon>(), section);
    }

    CTiglTransformation SectionToGlobal(CCPACSFuselageSection& section)
    {
        CCPACSFuselageSections& sections = *section.GetParent();
        if (sections.IsParent<CCPACSFuselage>()) {
            return SectionInComponent(*sections.GetParent<CCPACSFuselage>(), section);
        }
        return SectionInComponent(*sections.GetParent<CCPACSDuct>(), section);
    }

    template <class Element> CTiglTransformation ElementToGlobal(Element& element)
    {
        // element -> elements -> section
        return SectionToGlobal(*element.GetParent()->GetParent()) * element.GetSectionElementTransformation();
    }
} // namespace

CTiglTransformation GetLocalToGlobalTransformation(const CTiglUIDManager& uidManager, const std::string& uid)
{
    if (uidManager.IsUIDRegistered<CCPACSWingSection>(uid)) {
        return SectionToGlobal(uidManager.ResolveObject<CCPACSWingSection>(uid));
    }
    if (uidManager.IsUIDRegistered<CCPACSFuselageSection>(uid)) {
        return SectionToGlobal(uidManager.ResolveObject<CCPACSFuselageSection>(uid));
    }
    if (uidManager.IsUIDRegistered<CCPACSWingSectionElement>(uid)) {
        return ElementToGlobal(uidManager.ResolveObject<CCPACSWingSectionElement>(uid));
    }
    if (uidManager.IsUIDRegistered<CCPACSFuselageSectionElement>(uid)) {
        return ElementToGlobal(uidManager.ResolveObject<CCPACSFuselageSectionElement>(uid));
    }

    // throws TIGL_UID_ERROR if the uid is not supported
    return uidManager.GetRelativeComponent(uid).GetTransformationMatrix();
}
} // namespace tigl
