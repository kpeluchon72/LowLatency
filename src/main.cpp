#include "benchmark.hpp"
#include "cdf_benchmark.hpp"
#include "normal_cdf.hpp"
#include "workload.hpp"

#include <iomanip>
#include <iostream>
#include <string_view>
#include <vector>

template <auto CandidateFunction>
void runCDFCandidate(
    std::string_view name,
    const std::vector<double>& inputs,
    std::size_t timedRuns,
    double referenceEvaluationsPerSecond,
    double maximumAllowedCDFError) {

    const std::vector<CDFBenchmarkSample> samples =
        benchmarkCDF<CandidateFunction>(inputs, timedRuns);

    const CDFBenchmarkSummary benchmark =
        summarizeCDFSamples(samples);

    const CDFAccuracySummary accuracy =
        measureCDFAccuracy<
            CandidateFunction,
            normalCDF::reference>(inputs);

    displayCDFComparison(
        name,
        benchmark,
        accuracy,
        referenceEvaluationsPerSecond,
        maximumAllowedCDFError);
}


int main() {
   
    std::cout << "Low-latency pricing lab\n";


    WorkloadConfig config{1000, 1000};

    Workload workload = generateWorkload(config);

    const std::vector<BenchmarkSample> pricing1Samples = benchmarkPricing1(workload, 5);
    const std::vector<BenchmarkSample> pricing2Samples = benchmarkPricing2(workload, 5);

    const BenchmarkSummary pricing1Summary = summarizeSamples(pricing1Samples);
    const BenchmarkSummary pricing2Summary = summarizeSamples(pricing2Samples);

    const double speedup = pricing2Summary.medianCalculationsPerSecond / pricing1Summary.medianCalculationsPerSecond;

    std::cout << "Calculation count: "
              << workload.calculationCount()
              << '\n';

    displaySummary("Pricing 1 - reference", pricing1Summary);
    displaySummary("Pricing 2 - precomputed", pricing2Summary);

    std::cout << "\nPricing 2 speedup: "
              << std::fixed << std::setprecision(2)
              << speedup << "x\n";

    const std::vector<double> cdfInputs =
        generateCDFInputs(1'000'000, -8.0, 8.0);

    const std::vector<CDFBenchmarkSample> referenceSamples =
        benchmarkCDF<normalCDF::reference>(cdfInputs, 10);

    const CDFBenchmarkSummary referenceBenchmark =
        summarizeCDFSamples(referenceSamples);

    const CDFAccuracySummary referenceAccuracy =
        measureCDFAccuracy<
            normalCDF::reference,
            normalCDF::reference>(cdfInputs);

    // If each CDF evaluation has absolute error <= epsilon, the
    // Black-Scholes call/put price error is conservatively bounded by:
    //
    //   epsilon * (spot * exp(-qT) + strike * exp(-rT)).
    //
    // We allow $0.0001 of price error per share, which is $0.01 for a
    // standard 100-share contract. This is the engineering target,
    // not a universal market requirement.
    constexpr double maximumAllowedPriceError = 0.0001;

    // The current workload has spot <= 110, strike <= 120, and nonnegative
    // rates/yields, so both discount factors are <= 1. Therefore the largest
    // conservative pricing scale is 110 + 120 = 230.
    constexpr double maximumPricingScale = 230.0;

    // Rearranging the price-error bound gives:
    //
    //   allowed CDF error = allowed price error / maximum pricing scale.
    //
    // For this workload the limit is approximately 4.35e-7.
    constexpr double maximumAllowedCDFError =
        maximumAllowedPriceError
        / maximumPricingScale;
    

    std::cout << "\nNormal CDF comparison\n"
              << "Inputs: " << cdfInputs.size()
              << " from -8 to 8\n"
              << "Maximum accepted CDF error: "
              << std::scientific
              << maximumAllowedCDFError
              << std::defaultfloat
              << "\n\n";

    displayCDFComparisonHeader();

    displayCDFComparison(
        "std::erfc reference",
        referenceBenchmark,
        referenceAccuracy,
        referenceBenchmark.medianEvaluationsPerSecond,
        maximumAllowedCDFError);
    
    runCDFCandidate<normalCDF::abramowitzStegun>(
        "Abramowitz-Stegun", cdfInputs, 10,
        referenceBenchmark.medianEvaluationsPerSecond,
        maximumAllowedCDFError);

    runCDFCandidate<normalCDF::geluTanh>(
        "GELU tanh", cdfInputs, 10,
        referenceBenchmark.medianEvaluationsPerSecond,
        maximumAllowedCDFError);

    runCDFCandidate<normalCDF::logistic>(
        "Logistic", cdfInputs, 10,
        referenceBenchmark.medianEvaluationsPerSecond,
        maximumAllowedCDFError);

    runCDFCandidate<normalCDF::lookupLinear256>(
        "Lookup linear 256", cdfInputs, 10,
        referenceBenchmark.medianEvaluationsPerSecond,
        maximumAllowedCDFError);

    runCDFCandidate<normalCDF::lookupLinear1024>(
        "Lookup linear 1024", cdfInputs, 10,
        referenceBenchmark.medianEvaluationsPerSecond,
        maximumAllowedCDFError);

    runCDFCandidate<normalCDF::lookupLinear4096>(
        "Lookup linear 4096", cdfInputs, 10,
        referenceBenchmark.medianEvaluationsPerSecond,
        maximumAllowedCDFError);

    runCDFCandidate<normalCDF::piecewisePolynomial>(
        "Piecewise polynomial", cdfInputs, 10,
        referenceBenchmark.medianEvaluationsPerSecond,
        maximumAllowedCDFError);

    runCDFCandidate<normalCDF::codyRational>(
        "Cody rational", cdfInputs, 10,
        referenceBenchmark.medianEvaluationsPerSecond,
        maximumAllowedCDFError);

    runCDFCandidate<normalCDF::cephes>(
        "Cephes", cdfInputs, 10,
        referenceBenchmark.medianEvaluationsPerSecond,
        maximumAllowedCDFError);

    return 0;

}



