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
#include "test.h"
#include "tigl.h"
#include <cmath>

class CoordinateSystem : public ::testing::Test
{
protected:
    void Open(const char* file)
    {
        ASSERT_EQ(SUCCESS, tixiOpenDocument(file, &tixi));
        ASSERT_EQ(TIGL_SUCCESS, tiglOpenCPACSConfiguration(tixi, "", &tigl));
    }

    void TearDown() override
    {
        tiglCloseCPACSConfiguration(tigl);
        tixiCloseDocument(tixi);
    }

    TiglReturnCode Get(TiglCPACSConfigurationHandle handle, const char* uid)
    {
        return tiglGetCoordinateSystemByUID(handle, uid, &o[0], &o[1], &o[2], &x[0], &x[1], &x[2], &y[0], &y[1], &y[2],
                                            &z[0], &z[1], &z[2]);
    }

    static void ExpectNear(double a, double b, double c, const double (&v)[3])
    {
        EXPECT_NEAR(a, v[0], 1e-6);
        EXPECT_NEAR(b, v[1], 1e-6);
        EXPECT_NEAR(c, v[2], 1e-6);
    }

    TixiDocumentHandle tixi           = -1;
    TiglCPACSConfigurationHandle tigl = -1;
    double o[3], x[3], y[3], z[3];
};

TEST_F(CoordinateSystem, component)
{
    Open("TestData/transformation-benchmark.xml");

    // Wing2: absLocal, hangs on Wing1 -> Wing0
    ASSERT_EQ(TIGL_SUCCESS, Get(tigl, "Wing2"));
    ExpectNear(1.5, 2., 0., o);
    ExpectNear(1., 0., 0., x);
    ExpectNear(0., 1., 0., y);
    ExpectNear(0., 0., 1., z);
}

TEST_F(CoordinateSystem, sectionWithParentChain)
{
    Open("TestData/transformation-benchmark.xml");

    // wing (1.5, 2, 0) + positioning (0, 1, 0)
    // + section (-0.5, 0, 0)
    ASSERT_EQ(TIGL_SUCCESS, Get(tigl, "Cpacs2Test_Wing2_Sec2"));
    ExpectNear(1., 3., 0., o);
}

TEST_F(CoordinateSystem, rotatedSectionAndElement)
{
    Open("TestData/compseg-rotated.xml");
    const double s = 0.70710678; // sin(45 deg)

    // section: x scaled by sqrt(2), 45 deg about z
    ASSERT_EQ(TIGL_SUCCESS, Get(tigl, "D150_wing_1Section3ID"));
    ExpectNear(0., 30., 0., o);
    ExpectNear(1., 1., 0., x);
    ExpectNear(-s, s, 0., y);
    ExpectNear(0., 0., 1., z);

    // element: same origin, scaled by 10
    ASSERT_EQ(TIGL_SUCCESS, Get(tigl, "D150_wing_1Section3IDElement1"));
    ExpectNear(0., 30., 0., o);
    ExpectNear(10., 10., 0., x);
    ExpectNear(-10. * s, 10. * s, 0., y);
    ExpectNear(0., 0., 10., z);
}

TEST_F(CoordinateSystem, errors)
{
    Open("TestData/transformation-benchmark.xml");

    EXPECT_EQ(TIGL_NOT_FOUND, Get(-1, "Wing2"));
    EXPECT_EQ(TIGL_UID_ERROR, Get(tigl, "nope"));
    EXPECT_EQ(TIGL_NULL_POINTER, Get(tigl, nullptr));
}

TEST_F(CoordinateSystem, fuselageAndDuct)
{
    Open("TestData/simpletest_ducts.xml");

    // positionings: -0.5 + 2 = 1.5 in x
    // fuselage: scaled by (1.5, 0.5, 0.5), moved by 0.25
    ASSERT_EQ(TIGL_SUCCESS, Get(tigl, "D150_Fuselage_1Section3ID"));
    ExpectNear(2.5, 0., 0., o);
    ExpectNear(1.5, 0., 0., x);
    ExpectNear(0., 0.5, 0., y);
    ExpectNear(0., 0., 0.5, z);
    ASSERT_EQ(TIGL_SUCCESS, Get(tigl, "D150_Fuselage_1Section3IDElement1"));
    ExpectNear(2.5, 0., 0., o);

    // duct: scaled by (0.5, 0.25, 0.1), moved by (-1, 0, -0.5)
    ASSERT_EQ(TIGL_SUCCESS, Get(tigl, "D150_Duct_2Section3ID"));
    ExpectNear(-0.25, 0., -0.5, o);
    ExpectNear(0.5, 0., 0., x);
    ExpectNear(0., 0.25, 0., y);
    ExpectNear(0., 0., 0.1, z);
    ASSERT_EQ(TIGL_SUCCESS, Get(tigl, "D150_Duct_2Section3IDElement1"));
    ExpectNear(-0.25, 0., -0.5, o);
}

TEST_F(CoordinateSystem, pylon)
{
    Open("TestData/simpletest-pylon.cpacs.xml");
    const double sin20 = 0.34202014;
    const double cos20 = 0.93969262;

    // pylon: x scaled by 0.7,
    // then local x -> -z, y -> x, z -> -y
    ASSERT_EQ(TIGL_SUCCESS, Get(tigl, "Pylon_Sec3"));
    ExpectNear(-0.45 + 0.5 * cos20 + 0.9, 1., -0.12 + 0.7 * 0.5 * sin20, o);
    ExpectNear(0., 0., -0.7 * 0.1, x);
    ExpectNear(0.1, 0., 0., y);
    ExpectNear(0., -0.05, 0., z);
    ASSERT_EQ(TIGL_SUCCESS, Get(tigl, "Pylon_Sec3_El1"));
    ExpectNear(0.1, 0., 0., y);
}

TEST_F(CoordinateSystem, movedElementInRotatedSection)
{
    Open("TestData/IEA-15-240-RWT_CPACS_d.xml");
    const double angle = 15.5946 * 3.14159265358979 / 180.;

    // element moved by -2.62364 in x,
    // section rotated about y
    ASSERT_EQ(TIGL_SUCCESS, Get(tigl, "blade_section_1_element_1"));
    ExpectNear(-2.62364 * cos(angle), 0., 2.62364 * sin(angle), o);
    ExpectNear(5.2 * cos(angle), 0., -5.2 * sin(angle), x);
}
