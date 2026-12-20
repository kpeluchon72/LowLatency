#include "normal_cdf.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cmath>

namespace {

constexpr double inverseSqrtTwo =
    0.70710678118654752440;
constexpr double inverseSqrtTwoPi =
    0.39894228040143267794;

template <std::size_t CoefficientCount>
double evaluatePolynomial(
    double x,
    const std::array<double, CoefficientCount>& coefficients) {

    double result = coefficients.front();

    for (std::size_t index{1};
         index < coefficients.size();
         ++index) {
        result = result * x + coefficients[index];
    }

    return result;
}

// Evaluates x^N + coefficients[0] * x^(N-1) + ... . This is the
// denominator convention used by the Cephes p1evl routine.
template <std::size_t CoefficientCount>
double evaluatePolynomialWithLeadingOne(
    double x,
    const std::array<double, CoefficientCount>& coefficients) {

    double result = x + coefficients.front();

    for (std::size_t index{1};
         index < coefficients.size();
         ++index) {
        result = result * x + coefficients[index];
    }

    return result;
}

template <std::size_t IntervalCount>
double lookupLinear(double x) {
    constexpr double maximumInput = 8.0;

    static const std::array<double, IntervalCount + 1> table = [] {
        std::array<double, IntervalCount + 1> values{};

        for (std::size_t index{0}; index <= IntervalCount; ++index) {
            const double input = maximumInput
                * static_cast<double>(index)
                / static_cast<double>(IntervalCount);

            values[index] = normalCDF::reference(input);
        }

        return values;
    }();

    const double magnitude = std::abs(x);

    if (magnitude >= maximumInput) {
        return x < 0.0 ? 0.0 : 1.0;
    }

    const double tablePosition = magnitude
        * static_cast<double>(IntervalCount)
        / maximumInput;

    const std::size_t lowerIndex =
        static_cast<std::size_t>(tablePosition);

    const double fraction =
        tablePosition - static_cast<double>(lowerIndex);

    const double lowerValue = table[lowerIndex];
    const double upperValue = table[lowerIndex + 1];
    const double positiveValue =
        lowerValue + fraction * (upperValue - lowerValue);

    return x < 0.0 ? 1.0 - positiveValue : positiveValue;
}

struct PolynomialSegment {
    double center;
    std::array<double, 8> coefficients;
};

const std::array<PolynomialSegment, 16>& polynomialSegments() {
    static const std::array<PolynomialSegment, 16> segments = [] {
        std::array<PolynomialSegment, 16> result{};

        for (std::size_t index{0}; index < result.size(); ++index) {
            const double center =
                (static_cast<double>(index) + 0.5) * 0.5;
            const double centerSquared = center * center;
            const double centerCubed = centerSquared * center;
            const double centerFourth = centerSquared * centerSquared;
            const double centerFifth = centerFourth * center;
            const double centerSixth = centerCubed * centerCubed;
            const double density = inverseSqrtTwoPi
                * std::exp(-0.5 * centerSquared);

            result[index] = PolynomialSegment{
                center,
                {
                    normalCDF::reference(center),
                    density,
                    -center * density / 2.0,
                    (centerSquared - 1.0) * density / 6.0,
                    (-centerCubed + 3.0 * center) * density / 24.0,
                    (centerFourth - 6.0 * centerSquared + 3.0)
                        * density / 120.0,
                    (-centerFifth + 10.0 * centerCubed - 15.0 * center)
                        * density / 720.0,
                    (centerSixth - 15.0 * centerFourth
                        + 45.0 * centerSquared - 15.0)
                        * density / 5040.0
                }
            };

            // The Taylor approximation is already highly accurate, but
            // independently centered segments can differ by a few ulps at
            // their shared boundaries. Add a linear correction that makes
            // both endpoints exact, keeping the pieces continuous.
            auto evaluateAtOffset = [&result, index](double offset) {
                const auto& coefficients = result[index].coefficients;
                double value = coefficients.back();

                for (std::size_t coefficientIndex =
                         coefficients.size() - 1;
                     coefficientIndex > 0;
                     --coefficientIndex) {
                    value = value * offset
                        + coefficients[coefficientIndex - 1];
                }

                return value;
            };

            constexpr double halfWidth = 0.25;
            const double leftCorrection =
                normalCDF::reference(center - halfWidth)
                - evaluateAtOffset(-halfWidth);
            const double rightCorrection =
                normalCDF::reference(center + halfWidth)
                - evaluateAtOffset(halfWidth);

            result[index].coefficients[0] +=
                0.5 * (leftCorrection + rightCorrection);
            result[index].coefficients[1] +=
                (rightCorrection - leftCorrection)
                / (2.0 * halfWidth);
        }

        return result;
    }();

    return segments;
}

// C++ port of W. J. Cody's CALERF near-minimax rational approximation.
double codyErfc(double x) {
    constexpr double threshold = 0.46875;
    constexpr double inverseSqrtPi =
        0.56418958354775628695;

    constexpr std::array<double, 5> a{
        3.16112374387056560e0,
        1.13864154151050156e2,
        3.77485237685302021e2,
        3.20937758913846947e3,
        1.85777706184603153e-1
    };
    constexpr std::array<double, 4> b{
        2.36012909523441209e1,
        2.44024637934444173e2,
        1.28261652607737228e3,
        2.84423683343917062e3
    };
    constexpr std::array<double, 9> c{
        5.64188496988670089e-1,
        8.88314979438837594e0,
        6.61191906371416295e1,
        2.98635138197400131e2,
        8.81952221241769090e2,
        1.71204761263407058e3,
        2.05107837782607147e3,
        1.23033935479799725e3,
        2.15311535474403846e-8
    };
    constexpr std::array<double, 8> d{
        1.57449261107098347e1,
        1.17693950891312499e2,
        5.37181101862009858e2,
        1.62138957456669019e3,
        3.29079923573345963e3,
        4.36261909014324716e3,
        3.43936767414372164e3,
        1.23033935480374942e3
    };
    constexpr std::array<double, 6> p{
        3.05326634961232344e-1,
        3.60344899949804439e-1,
        1.25781726111229246e-1,
        1.60837851487422766e-2,
        6.58749161529837803e-4,
        1.63153871373020978e-2
    };
    constexpr std::array<double, 5> q{
        2.56852019228982242e0,
        1.87295284992346047e0,
        5.27905102951428412e-1,
        6.05183413124413191e-2,
        2.33520497626869185e-3
    };

    const double magnitude = std::abs(x);

    if (magnitude <= threshold) {
        const double squared = magnitude > 1.11e-16
            ? magnitude * magnitude
            : 0.0;
        double numerator = a[4] * squared;
        double denominator = squared;

        for (std::size_t index{0}; index < 3; ++index) {
            numerator = (numerator + a[index]) * squared;
            denominator = (denominator + b[index]) * squared;
        }

        const double erfValue = x
            * (numerator + a[3])
            / (denominator + b[3]);

        return 1.0 - erfValue;
    }

    double result{0.0};

    if (magnitude <= 4.0) {
        double numerator = c[8] * magnitude;
        double denominator = magnitude;

        for (std::size_t index{0}; index < 7; ++index) {
            numerator = (numerator + c[index]) * magnitude;
            denominator = (denominator + d[index]) * magnitude;
        }

        result = (numerator + c[7]) / (denominator + d[7]);
    } else {
        const double inverseSquared =
            1.0 / (magnitude * magnitude);
        double numerator = p[5] * inverseSquared;
        double denominator = inverseSquared;

        for (std::size_t index{0}; index < 4; ++index) {
            numerator = (numerator + p[index]) * inverseSquared;
            denominator = (denominator + q[index]) * inverseSquared;
        }

        result = inverseSquared
            * (numerator + p[4])
            / (denominator + q[4]);
        result = (inverseSqrtPi - result) / magnitude;
    }

    const double splitMagnitude =
        std::trunc(magnitude * 16.0) / 16.0;
    const double correction =
        (magnitude - splitMagnitude)
        * (magnitude + splitMagnitude);

    result *= std::exp(-splitMagnitude * splitMagnitude)
        * std::exp(-correction);

    return x < 0.0 ? 2.0 - result : result;
}

// Coefficients and evaluation regions from the Cephes ndtr/erf/erfc
// implementation. The benchmark domain does not require its underflow path.
constexpr std::array<double, 9> cephesP{
    2.46196981473530512524e-10,
    5.64189564831068821977e-1,
    7.46321056442269912687e0,
    4.86371970985681366614e1,
    1.96520832956077098242e2,
    5.26445194995477358631e2,
    9.34528527171957607540e2,
    1.02755188689515710272e3,
    5.57535335369399327526e2
};
constexpr std::array<double, 8> cephesQ{
    1.32281951154744992508e1,
    8.67072140885989742329e1,
    3.54937778887819891062e2,
    9.75708501743205489753e2,
    1.82390916687909736289e3,
    2.24633760818710981792e3,
    1.65666309194161350182e3,
    5.57535340817727675546e2
};
constexpr std::array<double, 6> cephesR{
    5.64189583547755073984e-1,
    1.27536670759978104416e0,
    5.01905042251180477414e0,
    6.16021097993053585195e0,
    7.40974269950448939160e0,
    2.97886665372100240670e0
};
constexpr std::array<double, 6> cephesS{
    2.26052863220117276590e0,
    9.39603524938001434673e0,
    1.20489539808096656605e1,
    1.70814450747565897222e1,
    9.60896809063285878198e0,
    3.36907645100081516050e0
};
constexpr std::array<double, 5> cephesT{
    9.60497373987051638749e0,
    9.00260197203842689217e1,
    2.23200534594684319226e3,
    7.00332514112805075473e3,
    5.55923013010394962768e4
};
constexpr std::array<double, 5> cephesU{
    3.35617141647503099647e1,
    5.21357949780152679795e2,
    4.59432382970980127987e3,
    2.26290000613890934246e4,
    4.92673942608635921086e4
};

double cephesErfc(double x);

double cephesErf(double x) {
    if (std::abs(x) > 1.0) {
        return 1.0 - cephesErfc(x);
    }

    const double squared = x * x;
    return x
        * evaluatePolynomial(squared, cephesT)
        / evaluatePolynomialWithLeadingOne(squared, cephesU);
}

double cephesErfc(double x) {
    const double magnitude = std::abs(x);

    if (magnitude < 1.0) {
        return 1.0 - cephesErf(x);
    }

    const double exponential = std::exp(-x * x);
    double numerator{0.0};
    double denominator{0.0};

    if (magnitude < 8.0) {
        numerator = evaluatePolynomial(magnitude, cephesP);
        denominator = evaluatePolynomialWithLeadingOne(magnitude, cephesQ);
    } else {
        numerator = evaluatePolynomial(magnitude, cephesR);
        denominator = evaluatePolynomialWithLeadingOne(magnitude, cephesS);
    }

    const double positiveValue =
        exponential * numerator / denominator;

    return x < 0.0 ? 2.0 - positiveValue : positiveValue;
}

} // namespace

double normalCDF::reference(double x) {
    return 0.5 * std::erfc(-x / std::sqrt(2.0));
}

double normalCDF::abramowitzStegun(double x) {
    constexpr double p = 0.2316419;
    constexpr double b1 = 0.319381530;
    constexpr double b2 = -0.356563782;
    constexpr double b3 = 1.781477937;
    constexpr double b4 = -1.821255978;
    constexpr double b5 = 1.330274429;
    constexpr double inverseSqrtTwoPi = 0.39894228040143267794;

    const double z = std::abs(x);
    const double t = 1.0 / (1.0 + p * z);

    const double density = inverseSqrtTwoPi * std::exp(-0.5 * z * z);
    const double polynomial = (((((b5*t + b4) * t + b3) * t + b2) * t + b1) * t);

    const double positiveCDF = 1.0 - density * polynomial;

    return x >= 0.0 ? positiveCDF : 1.0 - positiveCDF;

}

double normalCDF::geluTanh(double x) {
    // Normal-CDF approximation used by the tanh form of GELU.
    constexpr double sqrtTwoOverPi =
        0.79788456080286535588;
    constexpr double cubicCoefficient = 0.044715;

    const double transformed = sqrtTwoOverPi
        * (x + cubicCoefficient * x * x * x);

    return 0.5 * (1.0 + std::tanh(transformed));
}

double normalCDF::logistic(double x) {
    constexpr double scale = 1.702;
    return 1.0 / (1.0 + std::exp(-scale * x));
}

double normalCDF::lookupLinear256(double x) {
    return lookupLinear<256>(x);
}

double normalCDF::lookupLinear1024(double x) {
    return lookupLinear<1024>(x);
}

double normalCDF::lookupLinear4096(double x) {
    return lookupLinear<4096>(x);
}

double normalCDF::piecewisePolynomial(double x) {
    constexpr double maximumInput = 8.0;
    const double magnitude = std::abs(x);

    if (magnitude >= maximumInput) {
        return x < 0.0 ? 0.0 : 1.0;
    }

    if (x == 0.0) {
        return 0.5;
    }

    const auto& segments = polynomialSegments();
    const std::size_t segmentIndex = std::min(
        static_cast<std::size_t>(magnitude * 2.0),
        segments.size() - 1);
    const PolynomialSegment& segment = segments[segmentIndex];
    const double offset = magnitude - segment.center;

    double positiveValue = segment.coefficients.back();
    for (std::size_t index = segment.coefficients.size() - 1;
         index > 0;
         --index) {
        positiveValue = positiveValue * offset
            + segment.coefficients[index - 1];
    }

    positiveValue = std::clamp(positiveValue, 0.0, 1.0);
    return x < 0.0 ? 1.0 - positiveValue : positiveValue;
}

double normalCDF::codyRational(double x) {
    return 0.5 * codyErfc(-x * inverseSqrtTwo);
}

double normalCDF::cephes(double x) {
    const double transformed = x * inverseSqrtTwo;
    const double magnitude = std::abs(transformed);

    if (magnitude < 1.0) {
        return 0.5 + 0.5 * cephesErf(transformed);
    }

    double result = 0.5 * cephesErfc(magnitude);
    if (transformed > 0.0) {
        result = 1.0 - result;
    }

    return result;
}


