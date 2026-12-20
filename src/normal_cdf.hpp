#pragma once

namespace normalCDF {

    double reference(double x);
    double abramowitzStegun(double x);
    double geluTanh(double x);
    double logistic(double x);
    double lookupLinear256(double x);
    double lookupLinear1024(double x);
    double lookupLinear4096(double x);
    double piecewisePolynomial(double x);
    double codyRational(double x);
    double cephes(double x);

}
