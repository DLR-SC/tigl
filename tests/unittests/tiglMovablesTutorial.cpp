/*
* Copyright (C) 2026 German Aerospace Center (DLR/SC)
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
/**
* @file
* @brief Tests for the example data set of the "Modeling movables" documentation chapter
*        (doc/movables.md). If one of these tests fails, the documentation has to be updated.
*/

#include "test.h"
#include "tigl.h"
#include "CCPACSConfigurationManager.h"
#include "CCPACSConfiguration.h"
#include "CCPACSTrailingEdgeDevice.h"
#include "CCPACSLeadingEdgeDevice.h"
#include "CCPACSSpoiler.h"
#include "CCPACSControlSurfaceBorderLeadingEdge.h"
#include "CCPACSWing.h"
#include "CCPACSWingComponentSegment.h"
#include "ControlSurfaceDeviceHelper.h"
#include "generated/CPACSControlSurfacePath.h"
#include "CNamedShape.h"

#include <BRepCheck_Analyzer.hxx>
#include <BRepAlgoAPI_Common.hxx>
#include <BRepAlgoAPI_Cut.hxx>
#include <BRepBndLib.hxx>
#include <BRepGProp.hxx>
#include <Bnd_Box.hxx>
#include <GProp_GProps.hxx>

#include <algorithm>

#include <string>

class MovablesTutorial : public ::testing::Test
{
protected:
    void SetUp() override
    {
        ASSERT_EQ(SUCCESS, tixiOpenDocument("TestData/movables-tutorial.cpacs.xml", &tixiHandle));
        ASSERT_EQ(TIGL_SUCCESS, tiglOpenCPACSConfiguration(tixiHandle, "", &tiglHandle));
    }

    void TearDown() override
    {
        ASSERT_EQ(TIGL_SUCCESS, tiglCloseCPACSConfiguration(tiglHandle));
        ASSERT_EQ(SUCCESS, tixiCloseDocument(tixiHandle));
    }

    tigl::CCPACSConfiguration& Config()
    {
        return tigl::CCPACSConfigurationManager::GetInstance().GetConfiguration(tiglHandle);
    }

    TixiDocumentHandle tixiHandle           = -1;
    TiglCPACSConfigurationHandle tiglHandle = -1;
};

TEST_F(MovablesTutorial, listDevices)
{
    int count = 0;
    ASSERT_EQ(TIGL_SUCCESS, tiglGetControlSurfaceCount(tiglHandle, "MainWing_CS", &count));
    EXPECT_EQ(4, count); // 2 trailing edge devices, 1 leading edge device, 1 spoiler
    ASSERT_EQ(TIGL_SUCCESS, tiglGetControlSurfaceCount(tiglHandle, "VTP_CS", &count));
    EXPECT_EQ(1, count);

    char* uid = nullptr;
    ASSERT_EQ(TIGL_SUCCESS, tiglGetTrailingEdgeDeviceUID(tiglHandle, "MainWing_CS", 1, &uid));
    EXPECT_STREQ("FowlerFlap", uid);
    ASSERT_EQ(TIGL_SUCCESS, tiglGetTrailingEdgeDeviceUID(tiglHandle, "MainWing_CS", 2, &uid));
    EXPECT_STREQ("Aileron", uid);
    ASSERT_EQ(TIGL_SUCCESS, tiglGetLeadingEdgeDeviceUID(tiglHandle, "MainWing_CS", 1, &uid));
    EXPECT_STREQ("Slat", uid);
    ASSERT_EQ(TIGL_SUCCESS, tiglGetSpoilerUID(tiglHandle, "MainWing_CS", 1, &uid));
    EXPECT_STREQ("Spoiler", uid);
    ASSERT_EQ(TIGL_SUCCESS, tiglGetTrailingEdgeDeviceUID(tiglHandle, "VTP_CS", 1, &uid));
    EXPECT_STREQ("Rudder", uid);
    EXPECT_EQ(TIGL_INDEX_ERROR, tiglGetSpoilerUID(tiglHandle, "VTP_CS", 1, &uid));

    TiglControlSurfaceType type;
    ASSERT_EQ(TIGL_SUCCESS, tiglGetControlSurfaceType(tiglHandle, "Slat", &type));
    EXPECT_EQ(LEADING_EDGE_DEVICE, type);
    ASSERT_EQ(TIGL_SUCCESS, tiglGetControlSurfaceType(tiglHandle, "Aileron", &type));
    EXPECT_EQ(TRAILING_EDGE_DEVICE, type);
    ASSERT_EQ(TIGL_SUCCESS, tiglGetControlSurfaceType(tiglHandle, "Spoiler", &type));
    EXPECT_EQ(SPOILER, type);
}

TEST_F(MovablesTutorial, controlParameterRangeAndClamping)
{
    double pmin = 0., pmax = 0., p = 0.;
    ASSERT_EQ(TIGL_SUCCESS, tiglControlSurfaceGetMinimumControlParameter(tiglHandle, "Aileron", &pmin));
    ASSERT_EQ(TIGL_SUCCESS, tiglControlSurfaceGetMaximumControlParameter(tiglHandle, "Aileron", &pmax));
    EXPECT_DOUBLE_EQ(-1., pmin);
    EXPECT_DOUBLE_EQ(1., pmax);

    ASSERT_EQ(TIGL_SUCCESS, tiglControlSurfaceGetMinimumControlParameter(tiglHandle, "FowlerFlap", &pmin));
    ASSERT_EQ(TIGL_SUCCESS, tiglControlSurfaceGetMaximumControlParameter(tiglHandle, "FowlerFlap", &pmax));
    EXPECT_DOUBLE_EQ(0., pmin);
    EXPECT_DOUBLE_EQ(1., pmax);

    // the initial value is 0 (clamped into the range), values outside of the range are clamped
    ASSERT_EQ(TIGL_SUCCESS, tiglControlSurfaceGetControlParameter(tiglHandle, "Rudder", &p));
    EXPECT_DOUBLE_EQ(0., p);
    ASSERT_EQ(TIGL_SUCCESS, tiglControlSurfaceSetControlParameter(tiglHandle, "Rudder", 5.));
    ASSERT_EQ(TIGL_SUCCESS, tiglControlSurfaceGetControlParameter(tiglHandle, "Rudder", &p));
    EXPECT_DOUBLE_EQ(1., p);
}

TEST_F(MovablesTutorial, fowlerFlapIsTranslatedRigidly)
{
    auto& flap = Config().GetUIDManager().ResolveObject<tigl::CCPACSTrailingEdgeDevice>("FowlerFlap");
    const auto& cs   = tigl::ComponentSegment(flap);
    const auto& path = flap.GetPath();
    auto wingTrafo   = cs.GetWing().GetTransformation().getTransformationMatrix();

    gp_Pnt inner = wingTrafo.Transform(tigl::ControlSurfaceDeviceHelper::calc_hinge_point(
        path.GetInnerHingePoint(), flap.GetOuterShape().GetInnerBorder().GetEtaLE(), cs, &Config().GetUIDManager(),
        "inner"));
    gp_Pnt outer = wingTrafo.Transform(tigl::ControlSurfaceDeviceHelper::calc_hinge_point(
        path.GetOuterHingePoint(), flap.GetOuterShape().GetOuterBorder().GetEtaLE(), cs, &Config().GetUIDManager(),
        "outer"));

    // step at controlParameter = 1: inner and outer hinge translation (0.6, 0, -0.15)
    flap.SetControlParameter(1.0);
    gp_Trsf T = flap.GetFlapTransform();
    for (const gp_Pnt& p : {inner, outer}) {
        gp_Pnt q = p.Transformed(T);
        EXPECT_NEAR(0.6, q.X() - p.X(), 1e-6);
        EXPECT_NEAR(0.0, q.Y() - p.Y(), 1e-6);
        EXPECT_NEAR(-0.15, q.Z() - p.Z(), 1e-6);
    }

    // a point 1 m behind the hinge line moves down: positive hingeLineRotation = trailing edge down
    gp_Pnt aft = inner.Translated(gp_Vec(1., 0., 0.));
    EXPECT_LT(aft.Transformed(T).Z() - aft.Z(), -0.15);
}

namespace
{
double Volume(const TopoDS_Shape& shape)
{
    GProp_GProps props;
    BRepGProp::VolumeProperties(shape, props);
    return props.Mass();
}

// Turns the slat of the tutorial data set into a slat with a straight, blunt trailing edge,
// as described in the documentation: innerShape is removed, the trailing edge runs from
// xsiTEUpper on the upper skin to xsiTELower on the lower skin
void MakeFlatTrailingEdgeSlat(TixiDocumentHandle tixiHandle, double xsiTEUpper, double xsiTELower)
{
    char* xpathPtr = nullptr;
    ASSERT_EQ(SUCCESS, tixiUIDGetXPath(tixiHandle, "Slat", &xpathPtr));
    const std::string xpath = std::string(xpathPtr) + "/outerShape/";
    for (const char* border : {"innerBorder", "outerBorder"}) {
        const std::string b = xpath + border;
        ASSERT_EQ(SUCCESS, tixiRemoveElement(tixiHandle, (b + "/innerShape").c_str()));
        ASSERT_EQ(SUCCESS, tixiUpdateDoubleElement(tixiHandle, (b + "/xsiTEUpper").c_str(), xsiTEUpper, "%g"));
        ASSERT_EQ(SUCCESS, tixiUpdateDoubleElement(tixiHandle, (b + "/xsiTELower").c_str(), xsiTELower, "%g"));
    }
}

struct SlatResult
{
    double slatVolume;
    double slatInsideWingVolume;
    double cutOutVolume;
    double maxX;
};

SlatResult BuildFlatTrailingEdgeSlat(double xsiTEUpper, double xsiTELower)
{
    SlatResult result{};
    TixiDocumentHandle tixiHandle           = -1;
    TiglCPACSConfigurationHandle tiglHandle = -1;
    EXPECT_EQ(SUCCESS, tixiOpenDocument("TestData/movables-tutorial.cpacs.xml", &tixiHandle));
    MakeFlatTrailingEdgeSlat(tixiHandle, xsiTEUpper, xsiTELower);
    EXPECT_EQ(TIGL_SUCCESS, tiglOpenCPACSConfiguration(tixiHandle, "", &tiglHandle));

    auto& config = tigl::CCPACSConfigurationManager::GetInstance().GetConfiguration(tiglHandle);
    auto& slat   = config.GetUIDManager().ResolveObject<tigl::CCPACSLeadingEdgeDevice>("Slat");
    auto& wing   = config.GetWing("MainWing");
    EXPECT_EQ(tigl::CCPACSControlSurfaceBorderLeadingEdge::ShapeType::SIMPLE,
              slat.GetOuterShape().GetInnerBorder().GetShapeType());

    TopoDS_Shape slatShape = slat.GetFlapShape()->Shape();
    TopoDS_Shape cleanWing = wing.GetWingCleanShape()->Shape();
    EXPECT_TRUE(BRepCheck_Analyzer(slatShape).IsValid());

    result.slatVolume           = Volume(slatShape);
    result.slatInsideWingVolume = Volume(BRepAlgoAPI_Common(slatShape, cleanWing).Shape());
    result.cutOutVolume         = Volume(BRepAlgoAPI_Common(slat.GetCutOutShape()->Shape(), cleanWing).Shape());

    Bnd_Box box;
    BRepBndLib::AddOptimal(slatShape, box, Standard_False);
    double xmin, ymin, zmin, xmax, ymax, zmax;
    box.Get(xmin, ymin, zmin, xmax, ymax, zmax);
    result.maxX = xmax;

    EXPECT_EQ(TIGL_SUCCESS, tiglCloseCPACSConfiguration(tiglHandle));
    EXPECT_EQ(SUCCESS, tixiCloseDocument(tixiHandle));
    return result;
}
} // namespace

TEST(MovablesTutorialFlatSlat, slantedBluntTrailingEdge)
{
    const SlatResult slanted = BuildFlatTrailingEdgeSlat(0.15, 0.10);

    // the slat is entirely inside the clean wing and the wing cut-out has exactly the shape of the slat
    EXPECT_NEAR(slanted.slatVolume, slanted.slatInsideWingVolume, 1e-4 * slanted.slatVolume);
    EXPECT_NEAR(slanted.slatVolume, slanted.cutOutVolume, 1e-4 * slanted.slatVolume);

    // the trailing edge of the slat is located at xsi = 0.15 of the component segment (upper skin)
    TixiDocumentHandle tixiHandle           = -1;
    TiglCPACSConfigurationHandle tiglHandle = -1;
    ASSERT_EQ(SUCCESS, tixiOpenDocument("TestData/movables-tutorial.cpacs.xml", &tixiHandle));
    ASSERT_EQ(TIGL_SUCCESS, tiglOpenCPACSConfiguration(tixiHandle, "", &tiglHandle));
    double x = 0., y = 0., z = 0., xmaxExpected = -1e10;
    for (double eta : {0.25, 0.85}) {
        ASSERT_EQ(TIGL_SUCCESS, tiglWingComponentSegmentGetPoint(tiglHandle, "MainWing_CS", eta, 0.15, &x, &y, &z));
        xmaxExpected = std::max(xmaxExpected, x);
    }
    ASSERT_EQ(TIGL_SUCCESS, tiglCloseCPACSConfiguration(tiglHandle));
    ASSERT_EQ(SUCCESS, tixiCloseDocument(tixiHandle));
    EXPECT_NEAR(xmaxExpected, slanted.maxX, 1e-2);

    // the inclined trailing edge removes a wedge compared to a slat ending at 0.15 on both skins,
    // and adds one compared to a slat ending at 0.10 on both skins
    const SlatResult straight15 = BuildFlatTrailingEdgeSlat(0.15, 0.15);
    const SlatResult straight10 = BuildFlatTrailingEdgeSlat(0.10, 0.10);
    EXPECT_LT(slanted.slatVolume, straight15.slatVolume);
    EXPECT_GT(slanted.slatVolume, straight10.slatVolume);
}

TEST_F(MovablesTutorial, slatInnerShapeOnWingChord)
{
    // all xsi values of the slat border, including innerShape/xsiTE = 0.075, are relative to the wing chord:
    // the slat ends at xsi = 0.15 and its concave rear side reaches forward to xsi = 0.075
    auto& slat             = Config().GetUIDManager().ResolveObject<tigl::CCPACSLeadingEdgeDevice>("Slat");
    TopoDS_Shape slatShape = slat.GetFlapShape()->Shape();
    TopoDS_Shape cleanWing = Config().GetWing("MainWing").GetWingCleanShape()->Shape();
    EXPECT_TRUE(BRepCheck_Analyzer(slatShape).IsValid());

    const double volume = Volume(slatShape);
    EXPECT_NEAR(volume, Volume(BRepAlgoAPI_Common(slatShape, cleanWing).Shape()), 1e-4 * volume);
    EXPECT_NEAR(volume, Volume(BRepAlgoAPI_Common(slat.GetCutOutShape()->Shape(), cleanWing).Shape()),
                1e-4 * volume);

    Bnd_Box box;
    BRepBndLib::AddOptimal(slatShape, box, Standard_False);
    double xmin, ymin, zmin, xmax, ymax, zmax;
    box.Get(xmin, ymin, zmin, xmax, ymax, zmax);
    double x = 0., y = 0., z = 0., xmaxExpected = -1e10;
    for (double eta : {0.25, 0.85}) {
        ASSERT_EQ(TIGL_SUCCESS, tiglWingComponentSegmentGetPoint(tiglHandle, "MainWing_CS", eta, 0.15, &x, &y, &z));
        xmaxExpected = std::max(xmaxExpected, x);
    }
    EXPECT_NEAR(xmaxExpected, xmax, 1e-2);

    // the concave rear side lies between a straight cut at 0.075 and one at 0.15
    EXPECT_GT(volume, BuildFlatTrailingEdgeSlat(0.075, 0.075).slatVolume);
    EXPECT_LT(volume, BuildFlatTrailingEdgeSlat(0.15, 0.15).slatVolume);
}

TEST_F(MovablesTutorial, allDevicesCanBeBuilt)
{
    for (const char* uid : {"FowlerFlap", "Aileron", "Slat", "Spoiler", "Rudder"}) {
        ASSERT_EQ(TIGL_SUCCESS, tiglControlSurfaceSetControlParameter(tiglHandle, uid, 1.0));
    }
    for (const char* wingUID : {"MainWing", "VTP"}) {
        auto& wing = Config().GetWing(wingUID);
        PNamedShape loft = wing.GetLoft();
        ASSERT_TRUE(loft);
        EXPECT_TRUE(BRepCheck_Analyzer(wing.GetLoftWithCutouts()).IsValid()) << wingUID;
    }
}

TEST_F(MovablesTutorial, spoiler)
{
    auto& spoiler = Config().GetUIDManager().ResolveObject<tigl::CCPACSSpoiler>("Spoiler");
    auto& flap    = Config().GetUIDManager().ResolveObject<tigl::CCPACSTrailingEdgeDevice>("FowlerFlap");
    auto& wing    = Config().GetWing("MainWing");

    TopoDS_Shape spoilerShape = spoiler.GetFlapShape()->Shape();
    TopoDS_Shape cleanWing    = wing.GetWingCleanShape()->Shape();
    ASSERT_TRUE(BRepCheck_Analyzer(spoilerShape).IsValid());

    // the spoiler is inside the clean wing and the hole in the wing has exactly its shape
    const double vol = Volume(spoilerShape);
    EXPECT_GT(vol, 0.);
    EXPECT_NEAR(vol, Volume(BRepAlgoAPI_Common(spoilerShape, cleanWing).Shape()), 1e-4 * vol);
    EXPECT_NEAR(vol, Volume(BRepAlgoAPI_Common(spoiler.GetCutOutShape()->Shape(), cleanWing).Shape()), 1e-4 * vol);

    // the trailing edge of the spoiler reaches over the nose of the Fowler flap, without overlapping it,
    // since the flap has a leadingEdgeShape
    EXPECT_LT(Volume(BRepAlgoAPI_Common(spoilerShape, flap.GetFlapShape()->Shape()).Shape()), 1e-4 * vol);

    // the hinge line is on the upper skin at the leading edge of the spoiler. At controlParameter = 1
    // (hingeLineRotation = -45 deg) the hinge points stay in place and the trailing edge moves up
    gp_Pnt inner = spoiler.GetInnerHingePoint();
    gp_Pnt outer = spoiler.GetOuterHingePoint();
    ASSERT_EQ(TIGL_SUCCESS, tiglControlSurfaceSetControlParameter(tiglHandle, "Spoiler", 1.0));
    gp_Trsf T = spoiler.GetFlapTransform();
    EXPECT_LT(inner.Transformed(T).Distance(inner), 1e-8);
    EXPECT_LT(outer.Transformed(T).Distance(outer), 1e-8);
    gp_Pnt aft = inner.Translated(gp_Vec(0.5, 0., 0.));
    EXPECT_NEAR(0.5 * sin(M_PI / 4.), aft.Transformed(T).Z() - aft.Z(), 0.05);

    // with the hinge at the upper end of its front face, the raised spoiler does not swing into the wing
    // (apart from a tiny spanwise contact at the borders, since the hinge line is swept)
    TopoDS_Shape remainingWing = cleanWing;
    for (const auto& cutout : {spoiler.GetCutOutShape(), flap.GetCutOutShape()}) {
        remainingWing = BRepAlgoAPI_Cut(remainingWing, cutout->Shape()).Shape();
    }
    TopoDS_Shape raised = spoiler.GetTransformedFlapShape()->Shape();
    EXPECT_LT(Volume(BRepAlgoAPI_Common(raised, remainingWing).Shape()), 1e-2 * vol);
}
