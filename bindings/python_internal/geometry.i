/*
* Copyright (C) 2015 German Aerospace Center (DLR/SC)
*
* Created: 2015-11-20 Martin Siggel <Martin.Siggel@dlr.de>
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

%module (package="tigl3") geometry

%include common.i

%shared_ptr(CNamedShape)


%{
#include<TopoDS.hxx>
%}

%include math_headers.i
%include Geom_headers.i
%include TopoDS_headers.i


%import TopoDS.i
%import Geom.i

%import tmath.i
%import core.i

%{
// All includes that are required for the wrapper compilation
#include "tiglmathfunctions.h"
#include "CNamedShape.h"
#include "PNamedShape.h"
#include "CTiglPoint.h"
#include "CFunctionToBspline.h"
#include "CCPACSTransformation.h"
#include "CCSTCurveBuilder.h"
#include "ECPACSTranslationType.h"
#include "CTiglTransformation.h"
#include "ITiglGeometricComponent.h"
#include "CTiglError.h"
#include "CTiglShapeCache.h"
#include "CTiglPolyData.h"
#include "CWireToCurve.h"
#include "ListPNamedShape.h"
#include "CCPACSPoint.h"
#include "ECPACSTranslationType.h"
#include "CTiglAbstractGeometricComponent.h"
#include "CTiglAbstractSegment.h"
#include "CCPACSPointListRelXYZVector.h"
#include "generated/CPACSPointXYZ.h"
#include "generated/CPACSPointX.h"
#include "tiglcommonfunctions.h"
#include "CTiglBSplineAlgorithms.h"
#include "CTiglBSplineApproxInterp.h"
#include "CTiglBSplineFit.h"
#include "CPointsToLinearBSpline.h"
#include "CTiglArcLengthReparameterization.h"
#include "CTiglMakeLoft.h"
#include "CTiglProjectOnLinearSpline.h"
#include "CTiglInterpolateCurveNetwork.h"
#include "CTiglPointsToBSplineInterpolation.h"
#include "CTiglCurvesToSurface.h"
#include "CTiglIntersectBSplines.h"
#include "CTiglInterpolatePointsWithKinks.h"
#include "CTiglApproxResult.h"
#include "SurfTools.hxx"
#include "CTiglConcatSurfaces.h"
%}

%catch_exceptions()

%feature("autodoc", "3");

// rename file methods to python pep8 style
%rename("%(undercase)s", %$isfunction) "";

// CCPACSTransformation::getRotation() and getScaling() (returning a CTiglPoint) would hide the
// generated GetRotation() and GetScaling() (returning the CPACS point), since both are renamed to
// get_rotation and get_scaling. Keep these names for the helpers and expose the generated getters
// as get_rotation_point and get_scaling_point.
%rename(get_rotation_point) tigl::generated::CPACSTransformation::GetRotation;
%rename(get_scaling_point) tigl::generated::CPACSTransformation::GetScaling;

%template(CPointContainer) std::vector<gp_Pnt>;
%template(BSplineCurveList) std::vector<Handle(Geom_BSplineCurve)>;
%template(BSplineSurfaceList) std::vector<Handle(Geom_BSplineSurface)>;
%template(CurveList) std::vector<Handle(Geom_Curve)>;
%template(SurfaceList) std::vector<Handle(Geom_Surface)>;
%template(CurveIntersectionResultList) std::vector<tigl::CurveIntersectionResult>;

%boost_optional(tigl::CCPACSPointAbsRel)
%boost_optional(tigl::CCPACSPoint)
%boost_optional(tigl::ECPACSTranslationType)
%boost_optional(tigl::generated::CPACSPointX)
%boost_optional(tigl::generated::CPACSPointXYZ)

%include "CTiglConcatSurfaces.h"
%include "SurfTools.hxx"
%include "CTiglApproxResult.h"
%include "CTiglIntersectBSplines.h"
%include "CTiglPointsToBSplineInterpolation.h"
%include "CTiglInterpolateCurveNetwork.h"
%include "CTiglCurvesToSurface.h"
%include "tiglcommonfunctions.h"
%include "CTiglProjectOnLinearSpline.h"
%include "CTiglMakeLoft.h"
%include "CTiglArcLengthReparameterization.h"
%include "CPointsToLinearBSpline.h"
%include "CTiglBSplineApproxInterp.h"
%include "CTiglBSplineFit.h"
%include "CTiglBSplineAlgorithms.h"
%include "generated/CPACSPointX.h"
%include "ECPACSTranslationType.h"
%include "generated/CPACSPoint.h"
%include "generated/CPACSPointAbsRel.h"
%include "CCPACSPoint.h"
%include "CCPACSPointAbsRel.h"
%include "ECPACSTranslationType.h"
%include "CTiglTransformation.h"

// we want to replace Shape with another Shape function that returns by value
// as returning by ref can cause crashes in python
%extend CNamedShape {
    TopoDS_Shape Shape() const {
        return self->Shape();
    }
}
%ignore CNamedShape::Shape;
%include "CNamedShape.h"

%include "CSharedPtr.h"
%include "PNamedShape.h"
%include "CTiglPoint.h"
%include "generated/CPACSPointXYZ.h"
%include "generated/CPACSPointListRelXYZVector.h"
%include "CCPACSPointListRelXYZVector.h"
%include "CFunctionToBspline.h"
%include "generated/CPACSTransformation.h"
%include "CCPACSTransformation.h"
%include "CCSTCurveBuilder.h"
%include "ITiglGeometricComponent.h"
%include "CTiglAbstractGeometricComponent.h"
%include "CTiglAbstractSegment.h"
%include "CTiglShapeCache.h"
%include "CTiglPolyData.h"
%include "CWireToCurve.h"
%include "ListPNamedShape.h"
%include "CTiglInterpolatePointsWithKinks.h"

