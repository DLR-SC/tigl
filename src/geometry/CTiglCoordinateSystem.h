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
#ifndef CTIGLCOORDINATESYSTEM_H
#define CTIGLCOORDINATESYSTEM_H

#include "tigl_internal.h"
#include "CTiglTransformation.h"
#include <string>

namespace tigl
{
class CTiglUIDManager;

/// Matrix from local to global coordinates of an object
TIGL_EXPORT CTiglTransformation GetLocalToGlobalTransformation(const CTiglUIDManager& uidManager,
                                                               const std::string& uid);
} // namespace tigl

#endif
