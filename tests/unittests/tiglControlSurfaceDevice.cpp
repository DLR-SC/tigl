/*
 * Copyright (C) 2007-2013 German Aerospace Center (DLR/SC)
 *
 * Created: 2014-01-28 Mark Geiger <Mark.Geiger@dlr.de>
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

#include "test.h"
#include "CCPACSTrailingEdgeDevice.h"
#include "CCPACSLeadingEdgeDevice.h"
#include "CCPACSControlSurfaces.h"
#include "CCPACSWing.h"
#include "CCPACSWingComponentSegment.h"
#include "CCPACSConfigurationManager.h"
#include "CCPACSConfiguration.h"

#include "TopoDS_Face.hxx"
#include "TopExp_Explorer.hxx"
#include "BRepAdaptor_Surface.hxx"
#include "BRepLProp.hxx"
#include "BRepLProp_SLProps.hxx"
#include "BRepTools.hxx"
#include "GeomLProp_SLProps.hxx"
#include "gp_Pln.hxx"
#include "Geom_Plane.hxx"
#include "CNamedShape.h"
#include "tiglcommonfunctions.h"
#include <BRepGProp.hxx>
#include <GProp_GProps.hxx>
#include <BRepAlgoAPI_Common.hxx>
#include <BRepCheck_Analyzer.hxx>
#include <BRepAlgoAPI_Section.hxx>
#include <BRepBuilderAPI_MakeVertex.hxx>
#include <BRepExtrema_DistShapeShape.hxx>
#include <BRepIntCurveSurface_Inter.hxx>
#include <gp_Lin.hxx>
#include <algorithm>
#include <utility>
#include <tuple>
#include <vector>

using namespace std;

/******************************************************************************/

class TiglControlSurfaceDevice : public ::testing::Test
{
protected:
    static void SetUpTestCase()
    {
        const char* filename = "TestData/CPACS_30_aircraft_flaps.xml";
        ReturnCode tixiRet;
        TiglReturnCode tiglRet;

        tiglHandle = -1;
        tixiHandle = -1;

        tixiRet = tixiOpenDocument(filename, &tixiHandle);
        ASSERT_TRUE(tixiRet == SUCCESS);
        tiglRet = tiglOpenCPACSConfiguration(tixiHandle, "D150_VAMP", &tiglHandle);
        ASSERT_TRUE(tiglRet == TIGL_SUCCESS);
    }

    static void TearDownTestCase()
    {
        ASSERT_TRUE(tiglCloseCPACSConfiguration(tiglHandle) == TIGL_SUCCESS);
        ASSERT_TRUE(tixiCloseDocument(tixiHandle) == SUCCESS);
        tiglHandle = -1;
        tixiHandle = -1;
    }

    virtual void SetUp()
    {
    }
    virtual void TearDown()
    {
    }

    static TixiDocumentHandle tixiHandle;
    static TiglCPACSConfigurationHandle tiglHandle;
};

TixiDocumentHandle TiglControlSurfaceDevice::tixiHandle           = 0;
TiglCPACSConfigurationHandle TiglControlSurfaceDevice::tiglHandle = 0;

class TiglControlSurfaceDeviceSimple : public ::testing::Test
{
protected:
    static void SetUpTestCase()
    {
        const char* filename = "TestData/simpletest-flaps.cpacs.xml";
        ReturnCode tixiRet;
        TiglReturnCode tiglRet;

        tiglHandle = -1;
        tixiHandle = -1;

        tixiRet = tixiOpenDocument(filename, &tixiHandle);
        ASSERT_TRUE(tixiRet == SUCCESS);
        tiglRet = tiglOpenCPACSConfiguration(tixiHandle, "Cpacs2Test", &tiglHandle);
        ASSERT_TRUE(tiglRet == TIGL_SUCCESS);
    }

    static void TearDownTestCase()
    {
        ASSERT_TRUE(tiglCloseCPACSConfiguration(tiglHandle) == TIGL_SUCCESS);
        ASSERT_TRUE(tixiCloseDocument(tixiHandle) == SUCCESS);
        tiglHandle = -1;
        tixiHandle = -1;
    }

    virtual void SetUp()
    {
    }
    virtual void TearDown()
    {
    }

    static TixiDocumentHandle tixiHandle;
    static TiglCPACSConfigurationHandle tiglHandle;
};

TixiDocumentHandle TiglControlSurfaceDeviceSimple::tixiHandle           = 0;
TiglCPACSConfigurationHandle TiglControlSurfaceDeviceSimple::tiglHandle = 0;
//#########################################################################################################

TEST_F(TiglControlSurfaceDevice, tiglGetControlSurfaceCount)
{
    int numDevicesPtr = 0;

    ASSERT_EQ(TIGL_NULL_POINTER, tiglGetControlSurfaceCount(tiglHandle, "D150_VAMP_W1_CompSeg1", NULL));
    ASSERT_EQ(TIGL_UID_ERROR, tiglGetControlSurfaceCount(tiglHandle, "rmplstlzchn", &numDevicesPtr));
    ASSERT_EQ(TIGL_NOT_FOUND, tiglGetControlSurfaceCount(-1, "D150_VAMP_W1_CompSeg1", &numDevicesPtr));
    ASSERT_EQ(TIGL_SUCCESS, tiglGetControlSurfaceCount(tiglHandle, "D150_VAMP_W1_CompSeg1", &numDevicesPtr));
    ASSERT_EQ(numDevicesPtr, 6);
}

TEST_F(TiglControlSurfaceDevice, tiglGetTrailingEdgeDeviceUID)
{
    char* uid1 = nullptr;
    char* uid2 = nullptr;
    char* uid3 = nullptr;
    ASSERT_EQ(TIGL_NULL_POINTER, tiglGetTrailingEdgeDeviceUID(tiglHandle, "D150_VAMP_W1_CompSeg1", 1, NULL));
    ASSERT_EQ(TIGL_UID_ERROR, tiglGetTrailingEdgeDeviceUID(tiglHandle, "rmplstlzchn", 1, &uid1));
    ASSERT_EQ(TIGL_NOT_FOUND, tiglGetTrailingEdgeDeviceUID(-1, "D150_VAMP_W1_CompSeg1", 1, &uid1));
    ASSERT_EQ(TIGL_INDEX_ERROR, tiglGetTrailingEdgeDeviceUID(tiglHandle, "D150_VAMP_W1_CompSeg1", 0, &uid1));
    ASSERT_EQ(TIGL_SUCCESS, tiglGetTrailingEdgeDeviceUID(tiglHandle, "D150_VAMP_W1_CompSeg1", 1, &uid1));
    ASSERT_EQ(TIGL_SUCCESS, tiglGetTrailingEdgeDeviceUID(tiglHandle, "D150_VAMP_W1_CompSeg1", 2, &uid2));
    ASSERT_EQ(TIGL_SUCCESS, tiglGetTrailingEdgeDeviceUID(tiglHandle, "D150_VAMP_W1_CompSeg1", 3, &uid3));
    ASSERT_EQ(TIGL_INDEX_ERROR, tiglGetTrailingEdgeDeviceUID(tiglHandle, "D150_VAMP_W1_CompSeg1", 4, &uid3));
    ASSERT_STREQ(uid1, "D150_VAMP_W1_CompSeg1_innerFlap");
    ASSERT_STREQ(uid2, "D150_VAMP_W1_CompSeg1_outerFlap");
    ASSERT_STREQ(uid3, "D150_VAMP_W1_CompSeg1_aileron");
}

TEST_F(TiglControlSurfaceDevice, tiglGetLeadingEdgeDeviceUID)
{
    char* uid1 = nullptr;
    char* uid2 = nullptr;
    char* uid3 = nullptr;
    ASSERT_EQ(TIGL_NULL_POINTER, tiglGetLeadingEdgeDeviceUID(tiglHandle, "D150_VAMP_W1_CompSeg1", 1, NULL));
    ASSERT_EQ(TIGL_UID_ERROR, tiglGetLeadingEdgeDeviceUID(tiglHandle, "rmplstlzchn", 1, &uid1));
    ASSERT_EQ(TIGL_NOT_FOUND, tiglGetLeadingEdgeDeviceUID(-1, "D150_VAMP_W1_CompSeg1", 1, &uid1));
    ASSERT_EQ(TIGL_INDEX_ERROR, tiglGetLeadingEdgeDeviceUID(tiglHandle, "D150_VAMP_W1_CompSeg1", 0, &uid1));
    ASSERT_EQ(TIGL_SUCCESS, tiglGetLeadingEdgeDeviceUID(tiglHandle, "D150_VAMP_W1_CompSeg1", 1, &uid1));
    ASSERT_EQ(TIGL_SUCCESS, tiglGetLeadingEdgeDeviceUID(tiglHandle, "D150_VAMP_W1_CompSeg1", 2, &uid2));
    ASSERT_EQ(TIGL_SUCCESS, tiglGetLeadingEdgeDeviceUID(tiglHandle, "D150_VAMP_W1_CompSeg1", 3, &uid3));
    ASSERT_EQ(TIGL_INDEX_ERROR, tiglGetLeadingEdgeDeviceUID(tiglHandle, "D150_VAMP_W1_CompSeg1", 4, &uid3));
    ASSERT_STREQ(uid1, "D150_VAMP_W1_CompSeg1_innerLED");
    ASSERT_STREQ(uid2, "D150_VAMP_W1_CompSeg1_outerLED1");
    ASSERT_STREQ(uid3, "D150_VAMP_W1_CompSeg1_outerLED2");
}

TEST_F(TiglControlSurfaceDevice, tiglGetControlSurfaceType)
{
    TiglControlSurfaceType type1, type2, type3, type4, type5, type6;
    ASSERT_EQ(TIGL_UID_ERROR, tiglGetControlSurfaceType(tiglHandle, "rmplstlzchn", &type1));
    ASSERT_EQ(TIGL_NOT_FOUND, tiglGetControlSurfaceType(-1, "D150_VAMP_W1_CompSeg1_innerFlap", &type1));
    ASSERT_EQ(TIGL_SUCCESS, tiglGetControlSurfaceType(tiglHandle, "D150_VAMP_W1_CompSeg1_innerFlap", &type1));
    ASSERT_EQ(TIGL_SUCCESS, tiglGetControlSurfaceType(tiglHandle, "D150_VAMP_W1_CompSeg1_outerFlap", &type2));
    ASSERT_EQ(TIGL_SUCCESS, tiglGetControlSurfaceType(tiglHandle, "D150_VAMP_W1_CompSeg1_aileron", &type3));
    ASSERT_EQ(TIGL_SUCCESS, tiglGetControlSurfaceType(tiglHandle, "D150_VAMP_W1_CompSeg1_innerLED", &type4));
    ASSERT_EQ(TIGL_SUCCESS, tiglGetControlSurfaceType(tiglHandle, "D150_VAMP_W1_CompSeg1_outerLED1", &type5));
    ASSERT_EQ(TIGL_SUCCESS, tiglGetControlSurfaceType(tiglHandle, "D150_VAMP_W1_CompSeg1_outerLED2", &type6));
    ASSERT_EQ(TRAILING_EDGE_DEVICE, type1);
    ASSERT_EQ(TRAILING_EDGE_DEVICE, type2);
    ASSERT_EQ(TRAILING_EDGE_DEVICE, type3);
    ASSERT_EQ(LEADING_EDGE_DEVICE, type4);
    ASSERT_EQ(LEADING_EDGE_DEVICE, type5);      
    ASSERT_EQ(LEADING_EDGE_DEVICE, type6);
}

TEST_F(TiglControlSurfaceDevice, tiglControlSurfaceGetMinimumControlParameter)
{
    double controlParm1, controlParm2, controlParm3, controlParm4, controlParm5, controlParm6;
    ASSERT_EQ(TIGL_UID_ERROR,
              tiglControlSurfaceGetMinimumControlParameter(tiglHandle, "rmplstlzchn", &controlParm1));
    ASSERT_EQ(TIGL_NOT_FOUND,
              tiglControlSurfaceGetMinimumControlParameter(-1, "D150_VAMP_W1_CompSeg1_innerFlap", &controlParm1));
    ASSERT_EQ(TIGL_SUCCESS, tiglControlSurfaceGetMinimumControlParameter(
                                tiglHandle, "D150_VAMP_W1_CompSeg1_innerFlap", &controlParm1));
    ASSERT_EQ(TIGL_SUCCESS, tiglControlSurfaceGetMinimumControlParameter(
                                tiglHandle, "D150_VAMP_W1_CompSeg1_outerFlap", &controlParm2));
    ASSERT_EQ(TIGL_SUCCESS, tiglControlSurfaceGetMinimumControlParameter(
                                tiglHandle, "D150_VAMP_W1_CompSeg1_aileron", &controlParm3));
    ASSERT_EQ(TIGL_SUCCESS, tiglControlSurfaceGetMinimumControlParameter(
                                tiglHandle, "D150_VAMP_W1_CompSeg1_innerLED", &controlParm4));
    ASSERT_EQ(TIGL_SUCCESS, tiglControlSurfaceGetMinimumControlParameter(
                                tiglHandle, "D150_VAMP_W1_CompSeg1_outerLED1", &controlParm5));
    ASSERT_EQ(TIGL_SUCCESS, tiglControlSurfaceGetMinimumControlParameter(
                                tiglHandle, "D150_VAMP_W1_CompSeg1_outerLED2", &controlParm6));
    ASSERT_EQ(0, controlParm1);
    ASSERT_EQ(0, controlParm2);
    ASSERT_EQ(-1, controlParm3);
    ASSERT_EQ(0, controlParm4);
    ASSERT_EQ(0, controlParm5);
    ASSERT_EQ(0, controlParm6);
}

TEST_F(TiglControlSurfaceDevice, tiglControlSurfaceGetMaximumControlParameter)
{
    double controlParm1, controlParm2, controlParm3, controlParm4, controlParm5, controlParm6;
    ASSERT_EQ(TIGL_UID_ERROR,
              tiglControlSurfaceGetMaximumControlParameter(tiglHandle, "rmplstlzchn", &controlParm1));
    ASSERT_EQ(TIGL_NOT_FOUND,
              tiglControlSurfaceGetMaximumControlParameter(-1, "D150_VAMP_W1_CompSeg1_innerFlap", &controlParm1));
    ASSERT_EQ(TIGL_SUCCESS, tiglControlSurfaceGetMaximumControlParameter(
                                tiglHandle, "D150_VAMP_W1_CompSeg1_innerFlap", &controlParm1));
    ASSERT_EQ(TIGL_SUCCESS, tiglControlSurfaceGetMaximumControlParameter(
                                tiglHandle, "D150_VAMP_W1_CompSeg1_outerFlap", &controlParm2));
    ASSERT_EQ(TIGL_SUCCESS, tiglControlSurfaceGetMaximumControlParameter(
                                tiglHandle, "D150_VAMP_W1_CompSeg1_aileron", &controlParm3));
    ASSERT_EQ(TIGL_SUCCESS, tiglControlSurfaceGetMaximumControlParameter(
                                tiglHandle, "D150_VAMP_W1_CompSeg1_innerLED", &controlParm4));
    ASSERT_EQ(TIGL_SUCCESS, tiglControlSurfaceGetMaximumControlParameter(
                                tiglHandle, "D150_VAMP_W1_CompSeg1_outerLED1", &controlParm5));
    ASSERT_EQ(TIGL_SUCCESS, tiglControlSurfaceGetMaximumControlParameter(
                                tiglHandle, "D150_VAMP_W1_CompSeg1_outerLED2", &controlParm6));
    ASSERT_EQ(1, controlParm1);
    ASSERT_EQ(1, controlParm2);
    ASSERT_EQ(1, controlParm3);
    ASSERT_EQ(1, controlParm4);
    ASSERT_EQ(1, controlParm5);
    ASSERT_EQ(1, controlParm6);
}

TEST_F(TiglControlSurfaceDevice, tiglControlSurfaceGetAndSetControlParameter)
{
    double controlParm1, controlParm2, controlParm3, controlParm4, controlParm5, controlParm6;
    ASSERT_EQ(TIGL_UID_ERROR, tiglControlSurfaceGetControlParameter(tiglHandle, "rmplstlzchn", &controlParm1));
    ASSERT_EQ(TIGL_NOT_FOUND,
              tiglControlSurfaceGetControlParameter(-1, "D150_VAMP_W1_CompSeg1_innerFlap", &controlParm1));
    ASSERT_EQ(TIGL_SUCCESS,
              tiglControlSurfaceGetControlParameter(tiglHandle, "D150_VAMP_W1_CompSeg1_innerFlap", &controlParm1));
    ASSERT_EQ(TIGL_SUCCESS,
              tiglControlSurfaceGetControlParameter(tiglHandle, "D150_VAMP_W1_CompSeg1_outerFlap", &controlParm2));
    ASSERT_EQ(TIGL_SUCCESS,
              tiglControlSurfaceGetControlParameter(tiglHandle, "D150_VAMP_W1_CompSeg1_aileron", &controlParm3));
    ASSERT_EQ(TIGL_SUCCESS,
              tiglControlSurfaceGetControlParameter(tiglHandle, "D150_VAMP_W1_CompSeg1_innerLED", &controlParm4));
    ASSERT_EQ(TIGL_SUCCESS,
              tiglControlSurfaceGetControlParameter(tiglHandle, "D150_VAMP_W1_CompSeg1_outerLED1", &controlParm5));
    ASSERT_EQ(TIGL_SUCCESS,
              tiglControlSurfaceGetControlParameter(tiglHandle, "D150_VAMP_W1_CompSeg1_outerLED2", &controlParm6));
    ASSERT_EQ(0, controlParm1);
    ASSERT_EQ(0, controlParm2);
    ASSERT_EQ(0, controlParm3);
    ASSERT_EQ(0, controlParm4);
    ASSERT_EQ(0, controlParm5);
    ASSERT_EQ(0, controlParm6);

    double controlParm;

    // error codes for set control parameter
    ASSERT_EQ(TIGL_UID_ERROR, tiglControlSurfaceSetControlParameter(tiglHandle, "rmplstlzchn", 5.0));
    ASSERT_EQ(TIGL_NOT_FOUND, tiglControlSurfaceSetControlParameter(-1, "D150_VAMP_W1_CompSeg1_innerFlap", 5.0));

    // clamp to max/min control parameter
    ASSERT_EQ(TIGL_SUCCESS,
              tiglControlSurfaceSetControlParameter(tiglHandle, "D150_VAMP_W1_CompSeg1_innerFlap", 5.0));
    ASSERT_EQ(TIGL_SUCCESS,
              tiglControlSurfaceGetControlParameter(tiglHandle, "D150_VAMP_W1_CompSeg1_innerFlap", &controlParm));
    ASSERT_EQ(1, controlParm);

    ASSERT_EQ(TIGL_SUCCESS,
              tiglControlSurfaceSetControlParameter(tiglHandle, "D150_VAMP_W1_CompSeg1_innerFlap", -5.0));
    ASSERT_EQ(TIGL_SUCCESS,
              tiglControlSurfaceGetControlParameter(tiglHandle, "D150_VAMP_W1_CompSeg1_innerFlap", &controlParm));
    ASSERT_EQ(0, controlParm);

    // value between min and max
    ASSERT_EQ(TIGL_SUCCESS,
              tiglControlSurfaceSetControlParameter(tiglHandle, "D150_VAMP_W1_CompSeg1_innerFlap", 0.33));
    ASSERT_EQ(TIGL_SUCCESS,
              tiglControlSurfaceGetControlParameter(tiglHandle, "D150_VAMP_W1_CompSeg1_innerFlap", &controlParm));
    ASSERT_NEAR(0.33, controlParm, 1e-10);
}

TEST_F(TiglControlSurfaceDevice, CPACSTrailingEdgeDevices)
{
    tigl::CCPACSConfigurationManager& manager = tigl::CCPACSConfigurationManager::GetInstance();
    tigl::CCPACSConfiguration& config         = manager.GetConfiguration(tiglHandle);
    tigl::CCPACSWing& wing                    = config.GetWing(1);
    tigl::CCPACSWingComponentSegment& componentSegment =
        static_cast<tigl::CCPACSWingComponentSegment&>(wing.GetComponentSegment(1));
    tigl::generated::CPACSTrailingEdgeDevices& devices =
        *componentSegment.GetControlSurfaces()->GetTrailingEdgeDevices();

    // trailing edge device count
    ASSERT_EQ(devices.GetTrailingEdgeDeviceCount(), 3);

    // get trailing edge device by index
    ASSERT_EQ(devices.GetTrailingEdgeDevice(1).GetUID(), "D150_VAMP_W1_CompSeg1_innerFlap");
    ASSERT_EQ(devices.GetTrailingEdgeDevice(2).GetUID(), "D150_VAMP_W1_CompSeg1_outerFlap");
    ASSERT_EQ(devices.GetTrailingEdgeDevice(3).GetUID(), "D150_VAMP_W1_CompSeg1_aileron");
    ASSERT_THROW(devices.GetTrailingEdgeDevice(-1), tigl::CTiglError);
    ASSERT_THROW(devices.GetTrailingEdgeDevice(4), tigl::CTiglError);

    // get index of trailing edge device by uid
    ASSERT_EQ(devices.GetTrailingEdgeDeviceIndex("D150_VAMP_W1_CompSeg1_innerFlap"), 1);
    ASSERT_EQ(devices.GetTrailingEdgeDeviceIndex("D150_VAMP_W1_CompSeg1_outerFlap"), 2);
    ASSERT_EQ(devices.GetTrailingEdgeDeviceIndex("D150_VAMP_W1_CompSeg1_aileron"), 3);
    ASSERT_THROW(devices.GetTrailingEdgeDeviceIndex("WrongUID"), tigl::CTiglError);

    // get trailing edge device by uid
    ASSERT_EQ(devices.GetTrailingEdgeDevice("D150_VAMP_W1_CompSeg1_innerFlap").GetName(),
              devices.GetTrailingEdgeDevice(1).GetName());
    ASSERT_EQ(devices.GetTrailingEdgeDevice("D150_VAMP_W1_CompSeg1_outerFlap").GetName(),
              devices.GetTrailingEdgeDevice(2).GetName());
    ASSERT_EQ(devices.GetTrailingEdgeDevice("D150_VAMP_W1_CompSeg1_aileron").GetName(),
              devices.GetTrailingEdgeDevice(3).GetName());
    ASSERT_THROW(devices.GetTrailingEdgeDevice("WrongUID"), tigl::CTiglError);
}

TEST_F(TiglControlSurfaceDevice, CPACSLeadingEdgeDevices)
{
    tigl::CCPACSConfigurationManager& manager = tigl::CCPACSConfigurationManager::GetInstance();
    tigl::CCPACSConfiguration& config         = manager.GetConfiguration(tiglHandle);
    tigl::CCPACSWing& wing                    = config.GetWing(1);
    tigl::CCPACSWingComponentSegment& componentSegment =
        static_cast<tigl::CCPACSWingComponentSegment&>(wing.GetComponentSegment(1));
    tigl::generated::CPACSLeadingEdgeDevices& devices = *componentSegment.GetControlSurfaces()->GetLeadingEdgeDevices();

    // leading edge device count
    ASSERT_EQ(devices.GetLeadingEdgeDeviceCount(), 3);

    // get leading edge device by index
    ASSERT_EQ(devices.GetLeadingEdgeDevice(1).GetUID(), "D150_VAMP_W1_CompSeg1_innerLED");
    ASSERT_EQ(devices.GetLeadingEdgeDevice(2).GetUID(), "D150_VAMP_W1_CompSeg1_outerLED1");
    ASSERT_EQ(devices.GetLeadingEdgeDevice(3).GetUID(), "D150_VAMP_W1_CompSeg1_outerLED2");
    ASSERT_THROW(devices.GetLeadingEdgeDevice(-1), tigl::CTiglError);
    ASSERT_THROW(devices.GetLeadingEdgeDevice(4), tigl::CTiglError);

    // get index of leading edge device by uid
    ASSERT_EQ(devices.GetLeadingEdgeDeviceIndex("D150_VAMP_W1_CompSeg1_innerLED"), 1);
    ASSERT_EQ(devices.GetLeadingEdgeDeviceIndex("D150_VAMP_W1_CompSeg1_outerLED1"), 2);
    ASSERT_EQ(devices.GetLeadingEdgeDeviceIndex("D150_VAMP_W1_CompSeg1_outerLED2"), 3);
    ASSERT_THROW(devices.GetLeadingEdgeDeviceIndex("WrongUID"), tigl::CTiglError);

    // get leading edge device by uid
    ASSERT_EQ(devices.GetLeadingEdgeDevice("D150_VAMP_W1_CompSeg1_innerLED").GetName(),
              devices.GetLeadingEdgeDevice(1).GetName());
    ASSERT_EQ(devices.GetLeadingEdgeDevice("D150_VAMP_W1_CompSeg1_outerLED1").GetName(),
              devices.GetLeadingEdgeDevice(2).GetName());
    ASSERT_EQ(devices.GetLeadingEdgeDevice("D150_VAMP_W1_CompSeg1_outerLED2").GetName(),
              devices.GetLeadingEdgeDevice(3).GetName());
    ASSERT_THROW(devices.GetLeadingEdgeDevice("WrongUID"), tigl::CTiglError);
}


TEST_F(TiglControlSurfaceDevice, WingLoftWithCutoutsIsSolid)
{
    // The wing loft with control-surface cutouts removed must remain a
    // genuine TopoDS_SOLID (not a TopoDS_COMPOUND wrapping a solid), since
    // API consumers such as tiglCheckPointInside require a solid shape.
    tigl::CCPACSConfigurationManager& manager = tigl::CCPACSConfigurationManager::GetInstance();
    tigl::CCPACSConfiguration& config         = manager.GetConfiguration(tiglHandle);
    tigl::CCPACSWing& wing                    = config.GetWing(1);

    TopoDS_Shape loftWithCutouts = wing.GetLoftWithCutouts();
    ASSERT_EQ(loftWithCutouts.ShapeType(), TopAbs_SOLID);
}

TEST_F(TiglControlSurfaceDeviceSimple, setControlParameterAndExport)
{
    ASSERT_EQ(TIGL_SUCCESS, tiglControlSurfaceSetControlParameter(tiglHandle, "FlapInner", 1.0));
    tiglExportConfiguration(tiglHandle, "TestData/export/simpletest-flaps.stp", TIGL_TRUE, 0.0);
}

namespace
{
double ShapeVolume(const TopoDS_Shape& shape)
{
    GProp_GProps props;
    BRepGProp::VolumeProperties(shape, props);
    return props.Mass();
}
} // namespace

TEST_F(TiglControlSurfaceDeviceSimple, wingCutOutShape)
{
    // both devices of this file carry a wingCutOut, whose parent is the device itself
    auto& manager          = tigl::CCPACSConfigurationManager::GetInstance();
    auto& config           = manager.GetConfiguration(tiglHandle);
    auto& wing             = config.GetWing(1);
    auto& componentSegment = static_cast<tigl::CCPACSWingComponentSegment&>(wing.GetComponentSegment(1));
    auto& controlSurfaces  = *componentSegment.GetControlSurfaces();

    auto& flap = controlSurfaces.GetTrailingEdgeDevices()->GetTrailingEdgeDevice(1);
    ASSERT_EQ("FlapInner", flap.GetDefaultedUID());
    auto flapCutOut = flap.GetCutOutShape();
    ASSERT_TRUE(flapCutOut != nullptr);
    EXPECT_GT(ShapeVolume(flapCutOut->Shape()), 0.);

    // the border of this device gives xsiTEUpper and xsiTELower instead of xsiTE, and its cut out has
    // borders of its own, so that the cut out needs the chordwise position of the device border
    auto& led = controlSurfaces.GetLeadingEdgeDevices()->GetLeadingEdgeDevice(1);
    ASSERT_EQ("InnerLED", led.GetDefaultedUID());
    auto ledCutOut = led.GetCutOutShape();
    ASSERT_TRUE(ledCutOut != nullptr);
    EXPECT_GT(ShapeVolume(ledCutOut->Shape()), 0.);

    // the cut outs take material out of the wing
    EXPECT_LT(ShapeVolume(wing.GetLoftWithCutouts()), ShapeVolume(wing.GetLoft()->Shape()));
}

TEST_F(TiglControlSurfaceDeviceSimple, bug_780_reference_segment)
{
    // a test for Github issue #780, the flap should extend from eta 0.25
    // to eta 0.75 relative to the outer segment, not the component segment
    auto& manager          = tigl::CCPACSConfigurationManager::GetInstance();
    auto& config           = manager.GetConfiguration(tiglHandle);
    auto& wing             = config.GetWing(1);
    auto& componentSegment = static_cast<tigl::CCPACSWingComponentSegment&>(wing.GetComponentSegment(1));
    auto& devices          = *componentSegment.GetControlSurfaces()->GetTrailingEdgeDevices();
    auto& outer_flap       = devices.GetTrailingEdgeDevice(2);
    auto flap_shape        = outer_flap.GetFlapShape()->Shape();

    //To Do: With OpenCascade 7.x we can calculate a tight bounding box, instead of checking for
    //the extremal points along the y-axis
    gp_Pnt min, max;
    GetMinMaxPoint(flap_shape, gp_Vec(0., 1., 0.), min, max);
    EXPECT_NEAR(min.Y(), 1.25, 1e-2);
    EXPECT_NEAR(max.Y(), 1.75, 1e-2);
}

TEST(TiglControlSurfaceDeviceLED, issue_1490_border_without_shape)
{
    // A leading edge device border without innerShape, leadingEdgeShape or airfoil
    // (all optional in CPACS) describes a device with a straight, blunt trailing edge.
    TixiDocumentHandle tixiHandle         = -1;
    TiglCPACSConfigurationHandle tiglHandle = -1;
    ASSERT_EQ(SUCCESS, tixiOpenDocument("TestData/simpletest-flaps.cpacs.xml", &tixiHandle));

    char* ledXPathPtr = nullptr;
    ASSERT_EQ(SUCCESS, tixiUIDGetXPath(tixiHandle, "InnerLED", &ledXPathPtr));
    const std::string ledXPath(ledXPathPtr);
    ASSERT_EQ(SUCCESS, tixiRemoveElement(tixiHandle, (ledXPath + "/outerShape/innerBorder/innerShape").c_str()));
    ASSERT_EQ(SUCCESS, tixiRemoveElement(tixiHandle, (ledXPath + "/outerShape/outerBorder/innerShape").c_str()));
    // make the trailing edge of the outer border inclined
    ASSERT_EQ(SUCCESS, tixiUpdateDoubleElement(tixiHandle, (ledXPath + "/outerShape/outerBorder/xsiTEUpper").c_str(),
                                               0.12, "%g"));

    ASSERT_EQ(TIGL_SUCCESS, tiglOpenCPACSConfiguration(tixiHandle, "Cpacs2Test", &tiglHandle));

    auto& config           = tigl::CCPACSConfigurationManager::GetInstance().GetConfiguration(tiglHandle);
    auto& wing             = config.GetWing(1);
    auto& componentSegment = static_cast<tigl::CCPACSWingComponentSegment&>(wing.GetComponentSegment(1));
    auto& led = componentSegment.GetControlSurfaces()->GetLeadingEdgeDevices()->GetLeadingEdgeDevice("InnerLED");

    // neither border defines a shape
    for (const auto* border : {&led.GetOuterShape().GetInnerBorder(), &led.GetOuterShape().GetOuterBorder()}) {
        EXPECT_FALSE(border->GetInnerShape_choice1().is_initialized());
        EXPECT_FALSE(border->GetLeadingEdgeShape_choice2().is_initialized());
        EXPECT_FALSE(border->GetAirfoil_choice3().is_initialized());
    }

    PNamedShape ledShape;
    ASSERT_NO_THROW(ledShape = led.GetFlapShape());
    ASSERT_TRUE(ledShape != nullptr);
    const double ledVolume = ShapeVolume(ledShape->Shape());
    EXPECT_GT(ledVolume, 0.);
    // the device lives at the front of the wing, not behind its trailing edge
    EXPECT_LT(ledVolume, 0.1 * ShapeVolume(wing.GetLoft()->Shape()));

    // the device must not extend behind its trailing edge
    const gp_Vec upDir(0., 0., 1.);
    const double xTEInner = led.GetOuterShape().GetInnerBorder().GetCoordinateSystem(upDir).getTe().X();
    const double xTEOuter = led.GetOuterShape().GetOuterBorder().GetCoordinateSystem(upDir).getTe().X();
    gp_Pnt minPnt, maxPnt;
    GetMinMaxPoint(ledShape->Shape(), gp_Vec(1., 0., 0.), minPnt, maxPnt);
    EXPECT_LE(maxPnt.X(), std::max(xTEInner, xTEOuter) + 1e-3);
    EXPECT_GT(maxPnt.X(), std::max(xTEInner, xTEOuter) - 1e-2);

    // the wing cut out of the device can be built, too
    PNamedShape cutOut;
    ASSERT_NO_THROW(cutOut = led.GetCutOutShape());
    ASSERT_TRUE(cutOut != nullptr);
    EXPECT_GT(ShapeVolume(cutOut->Shape()), 0.);

    ASSERT_EQ(TIGL_SUCCESS, tiglCloseCPACSConfiguration(tiglHandle));
    ASSERT_EQ(SUCCESS, tixiCloseDocument(tixiHandle));
}

TEST_F(TiglControlSurfaceDeviceSimple, ledTrailingEdgePosition)
{
    // The trailing edge of a leading edge device must be located at xsiTEUpper/xsiTELower of the parent.
    // These values have to be converted into the coordinate system of the border, which spans from the
    // leading edge of the wing to the trailing edge of the device.
    auto& config           = tigl::CCPACSConfigurationManager::GetInstance().GetConfiguration(tiglHandle);
    auto& wing             = config.GetWing(1);
    auto& componentSegment = static_cast<tigl::CCPACSWingComponentSegment&>(wing.GetComponentSegment(1));
    auto& led = componentSegment.GetControlSurfaces()->GetLeadingEdgeDevices()->GetLeadingEdgeDevice("InnerLED");

    const auto& innerBorder = led.GetOuterShape().GetInnerBorder();
    const auto& outerBorder = led.GetOuterShape().GetOuterBorder();
    ASSERT_TRUE(innerBorder.GetInnerShape_choice1().is_initialized());

    EXPECT_NEAR(1., innerBorder.toBorderXsi(0.), 1e-12);
    EXPECT_NEAR(0., innerBorder.toBorderXsi(innerBorder.getXsiTE()), 1e-12);
    EXPECT_NEAR(0.5, innerBorder.toBorderXsi(0.5 * innerBorder.getXsiTE()), 1e-12);

    const gp_Vec upDir(0., 0., 1.);
    const double xTEInner = innerBorder.GetCoordinateSystem(upDir).getTe().X();
    const double xTEOuter = outerBorder.GetCoordinateSystem(upDir).getTe().X();

    gp_Pnt minPnt, maxPnt;
    GetMinMaxPoint(led.GetFlapShape()->Shape(), gp_Vec(1., 0., 0.), minPnt, maxPnt);
    EXPECT_NEAR(std::max(xTEInner, xTEOuter), maxPnt.X(), 1e-3);
}

TEST(TiglControlSurfaceDeviceLED, ledBorderWithZeroXsiTE)
{
    // A leading edge device border with its trailing edge at the leading edge of the wing has no extent
    TixiDocumentHandle tixiHandle           = -1;
    TiglCPACSConfigurationHandle tiglHandle = -1;
    ASSERT_EQ(SUCCESS, tixiOpenDocument("TestData/simpletest-flaps.cpacs.xml", &tixiHandle));

    char* ledXPathPtr = nullptr;
    ASSERT_EQ(SUCCESS, tixiUIDGetXPath(tixiHandle, "InnerLED", &ledXPathPtr));
    const std::string borderXPath = std::string(ledXPathPtr) + "/outerShape/innerBorder";
    ASSERT_EQ(SUCCESS, tixiUpdateDoubleElement(tixiHandle, (borderXPath + "/xsiTEUpper").c_str(), 0., "%g"));
    ASSERT_EQ(SUCCESS, tixiUpdateDoubleElement(tixiHandle, (borderXPath + "/xsiTELower").c_str(), 0., "%g"));

    ASSERT_EQ(TIGL_SUCCESS, tiglOpenCPACSConfiguration(tixiHandle, "Cpacs2Test", &tiglHandle));

    auto& config           = tigl::CCPACSConfigurationManager::GetInstance().GetConfiguration(tiglHandle);
    auto& componentSegment = static_cast<tigl::CCPACSWingComponentSegment&>(config.GetWing(1).GetComponentSegment(1));
    auto& led = componentSegment.GetControlSurfaces()->GetLeadingEdgeDevices()->GetLeadingEdgeDevice("InnerLED");

    EXPECT_THROW(led.GetOuterShape().GetInnerBorder().toBorderXsi(0.), tigl::CTiglError);
    EXPECT_THROW(led.GetOuterShape().GetInnerBorder().GetCoordinateSystem(gp_Vec(0., 0., 1.)), tigl::CTiglError);
    EXPECT_THROW(led.GetFlapShape(), tigl::CTiglError);

    ASSERT_EQ(TIGL_SUCCESS, tiglCloseCPACSConfiguration(tiglHandle));
    ASSERT_EQ(SUCCESS, tixiCloseDocument(tixiHandle));
}

TEST(TiglControlSurfaceDeviceLED, ledWingCutOutOfWholeWing)
{
    // A leading edge device whose trailing edge is at the trailing edge of the wing covers the whole chord.
    // Its wing cut-out must be built like its outer shape, from the whole wing profile.
    TixiDocumentHandle tixiHandle           = -1;
    TiglCPACSConfigurationHandle tiglHandle = -1;
    ASSERT_EQ(SUCCESS, tixiOpenDocument("TestData/simpletest-flaps.cpacs.xml", &tixiHandle));

    char* ledXPathPtr = nullptr;
    ASSERT_EQ(SUCCESS, tixiUIDGetXPath(tixiHandle, "InnerLED", &ledXPathPtr));
    const std::string ledXPath(ledXPathPtr);
    ASSERT_EQ(SUCCESS, tixiCheckElement(tixiHandle, (ledXPath + "/wingCutOut").c_str()));
    for (const char* border : {"/outerShape/innerBorder", "/outerShape/outerBorder"}) {
        for (const char* xsi : {"/xsiTEUpper", "/xsiTELower"}) {
            ASSERT_EQ(SUCCESS,
                      tixiUpdateDoubleElement(tixiHandle, (ledXPath + border + xsi).c_str(), 1., "%g"));
        }
    }

    ASSERT_EQ(TIGL_SUCCESS, tiglOpenCPACSConfiguration(tixiHandle, "Cpacs2Test", &tiglHandle));

    auto& config           = tigl::CCPACSConfigurationManager::GetInstance().GetConfiguration(tiglHandle);
    auto& componentSegment = static_cast<tigl::CCPACSWingComponentSegment&>(config.GetWing(1).GetComponentSegment(1));
    auto& led = componentSegment.GetControlSurfaces()->GetLeadingEdgeDevices()->GetLeadingEdgeDevice("InnerLED");

    PNamedShape cutOut;
    ASSERT_NO_THROW(cutOut = led.GetCutOutShape());
    ASSERT_TRUE(cutOut != nullptr);
    EXPECT_TRUE(BRepCheck_Analyzer(cutOut->Shape()).IsValid());

    // the cut-out contains the whole device
    PNamedShape ledShape = led.GetFlapShape();
    const double ledVolume = ShapeVolume(ledShape->Shape());
    EXPECT_GT(ledVolume, 0.);
    EXPECT_NEAR(ledVolume, ShapeVolume(BRepAlgoAPI_Common(ledShape->Shape(), cutOut->Shape()).Shape()), 1e-3 * ledVolume);

    ASSERT_EQ(TIGL_SUCCESS, tiglCloseCPACSConfiguration(tiglHandle));
    ASSERT_EQ(SUCCESS, tixiCloseDocument(tixiHandle));
}

namespace
{

/**
 * Checks that the outline of shape, in a plane slightly inside the given LED border, passes through the point
 * at xsiParent (relative to the chord of the parent) and relHeight between the lower and upper wing skin.
 */
void ExpectOutlineThroughLEDPoint(const TopoDS_Shape& shape, const tigl::CCPACSLeadingEdgeDevice& led,
                                  const tigl::CCPACSControlSurfaceBorderLeadingEdge& border, const TopoDS_Shape& wing,
                                  double xsiParent, double relHeight)
{
    // The border coordinate system spans from the leading edge of the wing to the trailing edge of the device.
    const auto coords   = border.GetCoordinateSystem(led.GetNormalOfControlSurfaceDevice());
    const gp_Vec normal = coords.getNormal().Normalized();
    const double chord  = coords.getLe().Distance(coords.getTe()) / border.getXsiTE();
    const gp_Vec offset = normal * (1e-4 * chord) * (normal.Dot(gp_Vec(0., 1., 0.)) > 0 ? 1. : -1.);
    const double b      = 1. - xsiParent / border.getXsiTE();
    const gp_Pnt start  = coords.getTe().XYZ() * (1. - b) + coords.getLe().XYZ() * b + offset.XYZ();

    std::vector<std::pair<double, gp_Pnt>> skin;
    BRepIntCurveSurface_Inter intersector;
    for (intersector.Init(wing, gp_Lin(start, coords.getYDir()), 1e-6); intersector.More(); intersector.Next()) {
        skin.emplace_back(intersector.W(), intersector.Pnt());
    }
    ASSERT_EQ(2u, skin.size());
    std::sort(skin.begin(), skin.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    const gp_Pnt expected = skin[0].second.XYZ() * (1. - relHeight) + skin[1].second.XYZ() * relHeight;

    BRepAlgoAPI_Section section(shape, gp_Pln(start, normal));
    ASSERT_TRUE(section.IsDone());
    BRepExtrema_DistShapeShape dist(section.Shape(), BRepBuilderAPI_MakeVertex(expected).Vertex());
    ASSERT_TRUE(dist.IsDone());
    EXPECT_LT(dist.Value(), 1e-3 * chord);
}

} // namespace

TEST(TiglControlSurfaceDeviceLED, ledWingCutOutNosePosition)
{
    // xsi of the cutOutProfileControlPoint is relative to the chord of the parent
    const double xsiNose   = 0.04;
    const double relHeight = 0.3;

    TixiDocumentHandle tixiHandle           = -1;
    TiglCPACSConfigurationHandle tiglHandle = -1;
    ASSERT_EQ(SUCCESS, tixiOpenDocument("TestData/simpletest-flaps.cpacs.xml", &tixiHandle));

    char* ledXPathPtr = nullptr;
    ASSERT_EQ(SUCCESS, tixiUIDGetXPath(tixiHandle, "InnerLED", &ledXPathPtr));
    const std::string cutOutXPath = std::string(ledXPathPtr) + "/wingCutOut";
    // use the borders of the device for the cut-out
    ASSERT_EQ(SUCCESS, tixiRemoveElement(tixiHandle, (cutOutXPath + "/innerBorder").c_str()));
    ASSERT_EQ(SUCCESS, tixiRemoveElement(tixiHandle, (cutOutXPath + "/outerBorder").c_str()));
    ASSERT_EQ(SUCCESS, tixiCreateElement(tixiHandle, cutOutXPath.c_str(), "cutOutProfileControlPoint"));
    for (const char* border : {"innerBorder", "outerBorder"}) {
        const std::string pointXPath = cutOutXPath + "/cutOutProfileControlPoint";
        ASSERT_EQ(SUCCESS, tixiCreateElement(tixiHandle, pointXPath.c_str(), border));
        const std::string borderXPath = pointXPath + "/" + border;
        ASSERT_EQ(SUCCESS, tixiAddDoubleElement(tixiHandle, borderXPath.c_str(), "relHeight", relHeight, "%g"));
        ASSERT_EQ(SUCCESS, tixiAddDoubleElement(tixiHandle, borderXPath.c_str(), "xsi", xsiNose, "%g"));
    }

    ASSERT_EQ(TIGL_SUCCESS, tiglOpenCPACSConfiguration(tixiHandle, "Cpacs2Test", &tiglHandle));

    auto& config           = tigl::CCPACSConfigurationManager::GetInstance().GetConfiguration(tiglHandle);
    auto& wing             = config.GetWing(1);
    auto& componentSegment = static_cast<tigl::CCPACSWingComponentSegment&>(wing.GetComponentSegment(1));
    auto& led = componentSegment.GetControlSurfaces()->GetLeadingEdgeDevices()->GetLeadingEdgeDevice("InnerLED");
    ASSERT_TRUE(led.GetWingCutOut()->GetCutOutProfileControlPoint().is_initialized());

    PNamedShape cutOut;
    ASSERT_NO_THROW(cutOut = led.GetCutOutShape());
    ExpectOutlineThroughLEDPoint(cutOut->Shape(), led, led.GetOuterShape().GetInnerBorder(),
                                 wing.GetWingCleanShape()->Shape(), xsiNose, relHeight);

    ASSERT_EQ(TIGL_SUCCESS, tiglCloseCPACSConfiguration(tiglHandle));
    ASSERT_EQ(SUCCESS, tixiCloseDocument(tixiHandle));
}

TEST_F(TiglControlSurfaceDeviceSimple, ledInnerShapePosition)
{
    // xsiTE of innerShape is relative to the chord of the parent
    auto& config           = tigl::CCPACSConfigurationManager::GetInstance().GetConfiguration(tiglHandle);
    auto& wing             = config.GetWing(1);
    auto& componentSegment = static_cast<tigl::CCPACSWingComponentSegment&>(wing.GetComponentSegment(1));
    auto& led = componentSegment.GetControlSurfaces()->GetLeadingEdgeDevices()->GetLeadingEdgeDevice("InnerLED");

    const auto& border = led.GetOuterShape().GetInnerBorder();
    ASSERT_TRUE(border.GetInnerShape_choice1().is_initialized());
    const auto& innerShape = *border.GetInnerShape_choice1();
    // the rear point of the device lies between the leading edge of the wing and the trailing edge of the device
    ASSERT_GT(innerShape.GetXsiTE(), 0.);
    ASSERT_LT(innerShape.GetXsiTE(), border.getXsiTE());

    ExpectOutlineThroughLEDPoint(led.GetFlapShape()->Shape(), led, border, wing.GetWingCleanShape()->Shape(),
                                 innerShape.GetXsiTE(), innerShape.GetRelHeightTE());
}

TEST(TiglControlSurfaceDeviceLED, ledInnerPointBehindTrailingEdgeThrowsReadableError)
{
    // An innerShape xsiTE behind the trailing edge of the device (here 0.5 > xsiTE = 0.08) is most likely written
    // for the old interpretation relative to the device. TiGL must report this instead of building broken geometry.
    TixiDocumentHandle tixiHandle           = -1;
    TiglCPACSConfigurationHandle tiglHandle = -1;
    ASSERT_EQ(SUCCESS, tixiOpenDocument("TestData/simpletest-flaps.cpacs.xml", &tixiHandle));

    char* ledXPathPtr = nullptr;
    ASSERT_EQ(SUCCESS, tixiUIDGetXPath(tixiHandle, "InnerLED", &ledXPathPtr));
    const std::string borderXPath = std::string(ledXPathPtr) + "/outerShape/innerBorder";
    ASSERT_EQ(SUCCESS, tixiUpdateDoubleElement(tixiHandle, (borderXPath + "/innerShape/xsiTE").c_str(), 0.5, "%g"));

    ASSERT_EQ(TIGL_SUCCESS, tiglOpenCPACSConfiguration(tixiHandle, "Cpacs2Test", &tiglHandle));

    auto& config           = tigl::CCPACSConfigurationManager::GetInstance().GetConfiguration(tiglHandle);
    auto& componentSegment = static_cast<tigl::CCPACSWingComponentSegment&>(config.GetWing(1).GetComponentSegment(1));
    auto& led = componentSegment.GetControlSurfaces()->GetLeadingEdgeDevices()->GetLeadingEdgeDevice("InnerLED");
    const auto& border = led.GetOuterShape().GetInnerBorder();

    // valid points lie between the leading edge of the wing and the trailing edge of the device
    EXPECT_NEAR(0.5, border.innerPointToBorderXsi(0.04, "xsi"), 1e-12);
    // inner point on the trailing edge of the device: flat trailing edge
    EXPECT_NEAR(0., border.innerPointToBorderXsi(0.08, "xsi"), 1e-12);
    EXPECT_THROW(border.innerPointToBorderXsi(-0.01, "xsi"), tigl::CTiglError);
    EXPECT_THROW(border.innerPointToBorderXsi(0.081, "xsi"), tigl::CTiglError);
    // 0 would be the leading edge of the wing; in the old interpretation, it was the trailing edge of the device
    try {
        border.innerPointToBorderXsi(0., "xsi");
        FAIL() << "Expected a CTiglError";
    }
    catch (const tigl::CTiglError& err) {
        const std::string msg = err.what();
        EXPECT_NE(std::string::npos, msg.find("replace it by 0.08")) << msg;
    }

    try {
        led.GetFlapShape();
        FAIL() << "Expected a CTiglError";
    }
    catch (const tigl::CTiglError& err) {
        const std::string msg = err.what();
        EXPECT_NE(std::string::npos, msg.find("innerShape/xsiTE")) << msg;
        EXPECT_NE(std::string::npos, msg.find("InnerLED")) << msg;
        // suggests the value converted from the old interpretation: (1 - 0.5) * 0.08 = 0.04
        EXPECT_NE(std::string::npos, msg.find("= 0.04")) << msg;
        EXPECT_NE(std::string::npos, msg.find("TiGL 3.5.0 and earlier")) << msg;
    }

    ASSERT_EQ(TIGL_SUCCESS, tiglCloseCPACSConfiguration(tiglHandle));
    ASSERT_EQ(SUCCESS, tixiCloseDocument(tixiHandle));
}

TEST(TiglControlSurfaceDeviceLED, ledInnerShapeOnTrailingEdge)
{
    // innerShape xsiTE = xsiTE of the border (0 in the old interpretation) gives a valid device and cut-out
    TixiDocumentHandle tixiHandle           = -1;
    TiglCPACSConfigurationHandle tiglHandle = -1;
    ASSERT_EQ(SUCCESS, tixiOpenDocument("TestData/simpletest-flaps.cpacs.xml", &tixiHandle));

    char* ledXPathPtr = nullptr;
    ASSERT_EQ(SUCCESS, tixiUIDGetXPath(tixiHandle, "InnerLED", &ledXPathPtr));
    const std::string borderXPath = std::string(ledXPathPtr) + "/outerShape/outerBorder";
    ASSERT_EQ(SUCCESS, tixiUpdateDoubleElement(tixiHandle, (borderXPath + "/innerShape/xsiTE").c_str(), 0.1, "%g"));

    ASSERT_EQ(TIGL_SUCCESS, tiglOpenCPACSConfiguration(tixiHandle, "Cpacs2Test", &tiglHandle));

    auto& config           = tigl::CCPACSConfigurationManager::GetInstance().GetConfiguration(tiglHandle);
    auto& wing             = config.GetWing(1);
    auto& componentSegment = static_cast<tigl::CCPACSWingComponentSegment&>(wing.GetComponentSegment(1));
    auto& led = componentSegment.GetControlSurfaces()->GetLeadingEdgeDevices()->GetLeadingEdgeDevice("InnerLED");

    PNamedShape flap;
    ASSERT_NO_THROW(flap = led.GetFlapShape());
    ASSERT_TRUE(flap);
    BRepCheck_Analyzer flapCheck(flap->Shape());
    EXPECT_TRUE(flapCheck.IsValid());
    GProp_GProps props;
    BRepGProp::VolumeProperties(flap->Shape(), props);
    EXPECT_GT(props.Mass(), 0.);

    PNamedShape loft;
    ASSERT_NO_THROW(loft = wing.GetLoft());
    BRepCheck_Analyzer loftCheck(loft->Shape());
    EXPECT_TRUE(loftCheck.IsValid());

    ASSERT_EQ(TIGL_SUCCESS, tiglCloseCPACSConfiguration(tiglHandle));
    ASSERT_EQ(SUCCESS, tixiCloseDocument(tixiHandle));
}

// parameters: modified element (uid, path) and its angle in degree
class TiglHingeLineRotation : public ::testing::TestWithParam<std::tuple<std::pair<std::string, std::string>, double>>
{
};

TEST_P(TiglHingeLineRotation, isRightHandedAroundHingeLine)
{
    // CPACS: hingeLineRotation is a positive rotation around the hinge line, heading from the inner to the outer
    // hinge point. This must hold independently of the orientation of the hinge line in space. Previously, the
    // direction of the deflection flipped when the hinge line crossed the global x-z-plane (e.g. for a VTP rotated
    // by 89 vs. 91 degrees).
    const auto& element = std::get<0>(GetParam());
    const double angle  = std::get<1>(GetParam());

    TixiHandleWrapper tixiHandle("TestData/simpletest-flaps.cpacs.xml");
    char* xpath = nullptr;
    ASSERT_EQ(SUCCESS, tixiUIDGetXPath(tixiHandle, element.first.c_str(), &xpath));
    ASSERT_EQ(SUCCESS, tixiUpdateDoubleElement(tixiHandle, (std::string(xpath) + element.second).c_str(), angle, "%g"));

    tigl::CCPACSConfiguration config(tixiHandle);
    config.ReadCPACS("Cpacs2Test");
    auto& componentSegment = static_cast<tigl::CCPACSWingComponentSegment&>(config.GetWing(1).GetComponentSegment(1));
    auto& ted = componentSegment.GetControlSurfaces()->GetTrailingEdgeDevices()->GetTrailingEdgeDevice("FlapOuter");
    ted.SetControlParameter(ted.GetMaxControlParameter()); // hingeLineRotation = 30 deg

    // FlapOuter also translates the hinge line. Transforming vectors instead of points ignores that translation.
    const gp_Ax1 hingeAxis(gp::Origin(), gp_Dir(gp_Vec(ted.GetInnerHingePoint(), ted.GetOuterHingePoint())));
    for (const gp_Vec& v : {gp_Vec(1., 0., 0.), gp_Vec(1., 0.5, 0.2)}) {
        EXPECT_NEAR(0., (v.Rotated(hingeAxis, 30. * M_PI / 180.) - v.Transformed(ted.GetFlapTransform())).Magnitude(),
                    1e-8);
    }

    // absolute check, independent of the hinge points: for the unrotated wing, the hinge line heads in +y direction,
    // hence a positive hingeLineRotation moves the trailing edge down
    if (angle == 0.) {
        EXPECT_LT(gp_Vec(1., 0., 0.).Transformed(ted.GetFlapTransform()).Z(), -0.4);
    }
}

INSTANTIATE_TEST_SUITE_P(
    TiglControlSurfaceDeviceTED, TiglHingeLineRotation,
    ::testing::Combine(::testing::Values(std::make_pair(std::string("Wing_transformation1_rotation1"), std::string("/x")),
                                         std::make_pair(std::string("Wing_transformation1_rotation1"), std::string("/z")),
                                         // FlapOuter lies on the outer segment
                                         std::make_pair(std::string("Wing_positioning3"), std::string("/dihedralAngle"))),
                       ::testing::Values(0., 30., 89., 90., 91., 150., 180., -89., -91.)));
