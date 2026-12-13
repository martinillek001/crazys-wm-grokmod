#ifndef CRAZYS_WM_MOD_CTAXES_H
#define CRAZYS_WM_MOD_CTAXES_H

#include <algorithm>

/// Pure helpers for the weekly tax calculation (cGame::HandleTaxes).
/// Tax rates are ratios (0.06 == 6%); influence is the player's city hall influence in percent (0..100).

/// Effective tax rate after the reduction gained from city hall influence.
/// Every 20 points of influence lower the tax rate by one percentage point (0.01),
/// but never below min_tax_rate. With no (or non-positive) influence the base rate is returned unchanged.
inline double effective_tax_rate(double tax_rate, double min_tax_rate, int influence) {
    if (influence <= 0) {
        return tax_rate;
    }
    int lowerBy = influence / 20;              // reduction in percentage points
    double amount = lowerBy / 100.0;           // convert percentage points to a ratio
    return std::max(min_tax_rate, tax_rate - amount);
}

/// Whether to show the "Consider bribing city officials" hint: only when the player has no influence yet.
inline bool should_suggest_bribing_officials(int influence) {
    return influence <= 0;
}

#endif //CRAZYS_WM_MOD_CTAXES_H
