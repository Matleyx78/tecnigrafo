// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

// The own properties of SPLINE (docs/tappe/0.8.2/PT23-proprieta.md, point 1).

#include "tg/core/document.hpp"
#include "tg/core/entity_properties.hpp"
#include "tg/core/spline.hpp"
#include "tg/core/spline_fit.hpp"
#include "tg/core/splinedit.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace tg::core {
namespace {

constexpr double kTolerance = 1e-9;

Spline splineOf(int degree, std::uint32_t flags, std::vector<double> knots,
                std::vector<Vec2> points, std::vector<double> weights = {}) {
    Spline spline;
    spline.degree = degree;
    spline.flags = flags;
    spline.knots = std::move(knots);
    spline.controlPoints = std::move(points);
    spline.weights = std::move(weights);
    return spline;
}

/// S2 of autocad-spline-passaggi (handle 8D): through 4 fit points, with
/// both tangents.
Spline s2() {
    Spline spline =
        splineOf(3, 1064,
                 {0.0, 0.0, 0.0, 0.0, 24.48040032352411, 46.48608140818949, 71.35875717900273,
                  71.35875717900273, 71.35875717900273, 71.35875717900273},
                 {{11.6, 52.3},
                  {9.604109185529647, 44.3877185569211},
                  {27.19662087371466, 92.31384074854263},
                  {44.6086756707811, 38.21256629136583},
                  {55.09837901631634, 83.51231248690384},
                  {60.1, 76.90000000000002}});
    spline.fitPoints = {
        {11.6, 52.3}, {26.4, 71.79999999999998}, {43.7, 58.2}, {60.1, 76.90000000000002}};
    spline.startTangent = Vec2{-0.2445904627489805, -0.9696264773263154};
    spline.endTangent = Vec2{0.6032669379568075, -0.7975393417056102};
    spline.fitTolerance = 1e-10;
    return spline;
}

/// V3 of autocad-splinedit: by control vertices, degree 5.
Spline v3() {
    return splineOf(5, 8,
                    {0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 1.0, 1.0, 1.0, 2.0, 2.0, 2.0, 2.0, 2.0, 2.0},
                    {{131.9, -121.4},
                     {139.34, -110.12},
                     {145.28, -106.76},
                     {150.2125, -107.835},
                     {159.0475, -111.885},
                     {167.7925, -105.795},
                     {172.885, -104.28},
                     {179.44, -108.36},
                     {188.2, -122.1}});
}

/// R2 of autocad-spline-razionali after its weights: closed (the first
/// control point is the last), rational, 70 = 13.
Spline r2() {
    return splineOf(3, 13, {0.0, 0.0, 0.0, 0.0, 1.0, 2.0, 3.0, 4.0, 5.0, 5.0, 5.0, 5.0},
                    {{132.4833333333333, 17.68333333333332},
                     {137.5666666666666, 21.2},
                     {142.1, 34.2},
                     {122.8, 42.29999999999999},
                     {108.1, 29.9},
                     {111.6, 13.1},
                     {127.4, 14.16666666666666},
                     {132.4833333333333, 17.68333333333332}},
                    {1.85, 1.0, 3.2, 1.0, 1.0, 1.0, 1.0, 1.0});
}

/// The straight spline (0,0) to (10,0).
Spline linear() {
    return splineOf(1, 8, {0.0, 0.0, 1.0, 1.0}, {{0.0, 0.0}, {10.0, 0.0}});
}

/// A spline solid-space refuses (D12): a single point.
Spline refused() {
    return splineOf(1, 8, {0.0, 0.0, 1.0, 1.0}, {{2.0, 3.0}, {2.0, 3.0}});
}

EntityRecord recordOf(const Spline& spline) {
    return EntityRecord{EntityId{300}, Entity{spline}};
}

std::vector<OwnProperty> propertiesOf(const Spline& spline) {
    const Document document = Document::newDrawing();
    return ownProperties(document, recordOf(spline));
}

std::vector<std::string> namesOf(const std::vector<OwnProperty>& properties) {
    std::vector<std::string> names;
    names.reserve(properties.size());
    for (const OwnProperty& property : properties) {
        names.push_back(property.name);
    }
    return names;
}

const OwnProperty* find(const std::vector<OwnProperty>& properties, std::string_view name) {
    for (const OwnProperty& property : properties) {
        if (property.name == name) {
            return &property;
        }
    }
    return nullptr;
}

PropertyChange change(const Spline& spline, std::string_view name, const PropertyValue& value) {
    const Document document = Document::newDrawing();
    return withOwnProperty(document, recordOf(spline), name, value);
}

/// The spline after setting `name` to `value`; a refusal fails the test.
Spline changed(const Spline& spline, std::string_view name, const PropertyValue& value) {
    const PropertyChange result = change(spline, name, value);
    EXPECT_TRUE(result.refusal.empty()) << name << ": " << result.refusal;
    EXPECT_FALSE(result.extras);
    if (!result.entity || !std::holds_alternative<Spline>(*result.entity)) {
        ADD_FAILURE() << "no spline after " << name;
        return spline;
    }
    return std::get<Spline>(*result.entity);
}

FitInput fitOf(const Spline& spline) {
    const std::optional<FitInput> fit = fitInputOf(spline);
    if (!fit) {
        ADD_FAILURE() << "Expected fit data";
        return FitInput{};
    }
    return *fit;
}

Spline valueOf(const std::optional<Spline>& spline) {
    if (!spline) {
        ADD_FAILURE() << "Expected a spline";
        return Spline{};
    }
    return *spline;
}

TEST(SplinePropertiesTest, S2ThroughFitPointsWithTangents) {
    const std::vector<OwnProperty> properties = propertiesOf(s2());
    EXPECT_EQ(
        namesOf(properties),
        (std::vector<std::string>{
            "method",      "degree",   "closed",   "knots-from", "fit-tolerance", "start-tangent",
            "end-tangent", "control1", "control2", "control3",   "control4",      "control5",
            "control6",    "weight1",  "weight2",  "weight3",    "weight4",       "weight5",
            "weight6",     "fit1",     "fit2",     "fit3",       "fit4",          "~length"}));
    EXPECT_EQ(std::get<std::string>(find(properties, "method")->value), "fit");
    EXPECT_TRUE(find(properties, "method")->readOnly);
    EXPECT_EQ(std::get<double>(find(properties, "degree")->value), 3.0);
    EXPECT_TRUE(find(properties, "degree")->readOnly);
    EXPECT_FALSE(std::get<bool>(find(properties, "closed")->value));
    EXPECT_FALSE(find(properties, "closed")->readOnly);
    EXPECT_EQ(std::get<std::string>(find(properties, "knots-from")->value), "chord");
    // AutoCAD's 1e-10 is the tolerance 0 (fitInputOf()).
    EXPECT_EQ(std::get<double>(find(properties, "fit-tolerance")->value), 0.0);
    EXPECT_EQ(std::get<Vec2>(find(properties, "start-tangent")->value),
              (Vec2{-0.2445904627489805, -0.9696264773263154}));
    EXPECT_TRUE(find(properties, "start-tangent")->readOnly);
    EXPECT_TRUE(find(properties, "end-tangent")->readOnly);
    EXPECT_EQ(std::get<Vec2>(find(properties, "control2")->value), s2().controlPoints[1]);
    EXPECT_EQ(std::get<double>(find(properties, "weight6")->value), 1.0);
    EXPECT_EQ(std::get<Vec2>(find(properties, "fit3")->value), (Vec2{43.7, 58.2}));
    const OwnProperty* length = find(properties, "~length");
    ASSERT_NE(length, nullptr);
    EXPECT_EQ(length->kind, PropertyKind::Distance);
    EXPECT_TRUE(length->readOnly);
    EXPECT_GT(std::get<double>(length->value), 0.0);
}

TEST(SplinePropertiesTest, V3ByControlVertices) {
    const std::vector<OwnProperty> properties = propertiesOf(v3());
    std::vector<std::string> expected{"method", "degree", "closed"};
    for (int i = 1; i <= 9; ++i) {
        expected.push_back("control" + std::to_string(i));
    }
    for (int i = 1; i <= 9; ++i) {
        expected.push_back("weight" + std::to_string(i));
    }
    expected.emplace_back("~length");
    EXPECT_EQ(namesOf(properties), expected);
    EXPECT_EQ(std::get<std::string>(find(properties, "method")->value), "cv");
    EXPECT_EQ(std::get<double>(find(properties, "degree")->value), 5.0);
}

TEST(SplinePropertiesTest, R2ClosedAndRationalHasAnArea) {
    const std::vector<OwnProperty> properties = propertiesOf(r2());
    EXPECT_TRUE(std::get<bool>(find(properties, "closed")->value));
    EXPECT_EQ(std::get<double>(find(properties, "weight1")->value), 1.85);
    EXPECT_EQ(std::get<double>(find(properties, "weight3")->value), 3.2);
    const OwnProperty* area = find(properties, "~area");
    ASSERT_NE(area, nullptr);
    EXPECT_TRUE(area->readOnly);
    EXPECT_GT(std::get<double>(area->value), 0.0);
    EXPECT_EQ(namesOf(properties).back(), "~area");
}

// lunghezza-spline-area-cubica-origine of solid-space: length 4, open.
TEST(SplinePropertiesTest, LengthOfACubicAndNoAreaWhenOpen) {
    const Spline cubic =
        splineOf(3, 8 | kSplineClosed, {0, 0, 0, 0, 1, 1, 1, 1}, {{0, 0}, {1, 0}, {2, 1}, {2, 3}});
    const std::vector<OwnProperty> properties = propertiesOf(cubic);
    EXPECT_NEAR(std::get<double>(find(properties, "~length")->value), 4.0, kTolerance);
    // closed is isClosed(), not the bit of the file.
    EXPECT_FALSE(std::get<bool>(find(properties, "closed")->value));
    EXPECT_EQ(find(properties, "~area"), nullptr);
}

TEST(SplinePropertiesTest, ChangesCallTheOperationsOfSplinedit) {
    const Spline base = s2();
    EXPECT_EQ(changed(base, "control2", Vec2{10.0, 40.0}),
              valueOf(splineWithControlPoint(base, 1, Vec2{10.0, 40.0})));
    EXPECT_EQ(changed(base, "weight3", 1.5), valueOf(splineWithWeight(base, 2, 1.5)));
    EXPECT_EQ(changed(base, "closed", true), valueOf(closedSpline(base)));

    FitInput fit = fitOf(base);
    fit.tolerance = 0.4;
    EXPECT_EQ(changed(base, "fit-tolerance", 0.4), valueOf(refittedSpline(base, fit)));
    fit = fitOf(base);
    fit.knots = KnotMethod::Uniform;
    EXPECT_EQ(changed(base, "knots-from", std::string{"uniform"}),
              valueOf(refittedSpline(base, fit)));
    fit = fitOf(base);
    fit.points[1] = Vec2{26.0, 70.0};
    EXPECT_EQ(changed(base, "fit2", Vec2{26.0, 70.0}), valueOf(refittedSpline(base, fit)));

    const Spline closed = valueOf(closedSpline(base));
    EXPECT_EQ(changed(closed, "closed", false), valueOf(openedSpline(closed)));
}

TEST(SplinePropertiesTest, AValueEqualToTheCurrentOneChangesNothing) {
    const Spline base = s2();
    EXPECT_EQ(changed(base, "control2", base.controlPoints[1]), base);
    EXPECT_EQ(changed(base, "weight2", 1.0), base);
    EXPECT_EQ(changed(base, "closed", false), base);
    EXPECT_EQ(changed(base, "knots-from", std::string{"chord"}), base);
    EXPECT_EQ(changed(base, "fit-tolerance", 0.0), base);
}

TEST(SplinePropertiesTest, Refusals) {
    EXPECT_EQ(change(s2(), "degree", 2.0).refusal, kReadOnlyProperty);
    EXPECT_EQ(change(s2(), "method", std::string{"cv"}).refusal, kReadOnlyProperty);
    EXPECT_EQ(change(s2(), "start-tangent", Vec2{1, 0}).refusal, kReadOnlyProperty);
    EXPECT_EQ(change(s2(), "~length", 3.0).refusal, kReadOnlyProperty);
    EXPECT_EQ(change(s2(), "control7", Vec2{1, 0}).refusal, kUnknownProperty);
    EXPECT_EQ(change(s2(), "fit-tolerance", -1.0).refusal, kInvalidPropertyValue);
    EXPECT_EQ(change(s2(), "knots-from", std::string{"other"}).refusal, kInvalidPropertyValue);
    EXPECT_EQ(change(s2(), "weight1", 0.0).refusal, kInvalidPropertyValue);
    EXPECT_EQ(change(s2(), "control1", 1.0).refusal, kInvalidPropertyValue);
    EXPECT_EQ(change(v3(), "knots-from", std::string{"chord"}).refusal, kUnknownProperty);

    // A line that becomes a single point, and a ratio of weights beyond 2^20.
    const PropertyChange point = change(linear(), "control2", Vec2{0.0, 0.0});
    EXPECT_FALSE(point.entity);
    EXPECT_EQ(point.refusal, kInvalidPropertyValue);
    const PropertyChange heavy = change(linear(), "weight2", 2000000.0);
    EXPECT_FALSE(heavy.entity);
    EXPECT_EQ(heavy.refusal, kInvalidPropertyValue);
}

TEST(SplinePropertiesTest, ASplineSolidSpaceRefusesIsReadOnly) {
    Spline spline = refused();
    ASSERT_FALSE(acceptedBySolidSpace(spline));
    const std::vector<OwnProperty> properties = propertiesOf(spline);
    EXPECT_EQ(namesOf(properties),
              (std::vector<std::string>{"method", "degree", "closed", "control1", "control2",
                                        "weight1", "weight2"}));
    for (const OwnProperty& property : properties) {
        EXPECT_TRUE(property.readOnly) << property.name;
    }
    EXPECT_FALSE(std::get<bool>(find(properties, "closed")->value));
    EXPECT_EQ(change(spline, "closed", true).refusal, kReadOnlyProperty);
    EXPECT_EQ(change(spline, "control1", Vec2{0, 0}).refusal, kReadOnlyProperty);

    // closed comes from the bit of the file.
    spline.flags |= kSplineClosed;
    EXPECT_TRUE(std::get<bool>(find(propertiesOf(spline), "closed")->value));
}

}  // namespace
}  // namespace tg::core
