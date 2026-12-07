# Replacement power system — buying brief

For this compact N20 robot, shortlist a 2S LiPo pack, 7.4 V nominal / 8.4 V fully charged, 600–850 mAh, at least 20C rated discharge, with a 3-pin JST-XH balance connector and a matching main connector/pigtail. This is a design recommendation, not a measured consumption requirement. Prefer the lightest pack with adequate capacity and current capability. Check actual size before buying; the current CAD battery envelope is provisional.

Battery discharge capability is capacity in Ah times discharge C-rating. A 600 mAh 20C pack is nominally rated for 12 A; that does not force 12 A through the robot. Motor load determines consumption. The TB6612 and motor winding limits remain the bottlenecks. Exact N20 stall current is unknown; do not treat the driver's peak rating as continuous capacity.

## Online shortlist (listing prices checked 1 December 2026; stock and checkout price not confirmed)

| Option | Listed price | Link |
| --- | --- | --- |
| Orange Pro-Range 2S 600 mAh 45C | INR 519 | https://robu.in/product/pro-range-600mah-2s-50c-100c-lithium-polymer-battery-pack-lipo/ |
| Orange Pro-Range 2S 850 mAh 30C | INR 999 | https://robu.in/product/orange-850mah-2s-30c-60c-lithium-polymer-battery-pack-lipo/ |
| Bonka 2S 850 mAh 25C | INR 1039 | https://robu.in/product/bonka-7-4v-850mah-25c-2s-lithium-polymer-battery-pack/ |

Prices/spec names are from retailer category listings; detailed product pages were partially inaccessible. Confirm the label, connector, dimensions, weight and maximum CHARGE current before payment. Discharge C is not charge C.

## Charger

Best budget approach: use a shared institute/team adjustable balance charger. Set LiPo 2S and at most the pack's specified charge current; a conservative 1C setting is 0.6 A for 600 mAh or 0.85 A for 850 mAh, if permitted by the battery label.

- Low-cost candidate: IMAX B3 AC Pro, listed INR 336: https://robu.in/product/b3ac-compact-balance-charger-2s-3s-lipo/ . Exact output current and quality were not verified, so this is not an unconditional battery/charger pairing. Buy only after checking its current is within the pack's permitted charge rate.
- Branded compact candidate: SkyRC E3, listed INR 1689: https://robu.in/product/skyrc-e3-ac-2s-3s-li-po-battery-charger-v2-original/ . Manufacturer manual specifies up to 1.2 A. This can exceed 1C for these small packs; use only if the pack explicitly permits that charge current. An adjustable charger is preferable for flexibility.

Do not charge a 2S pack with a TP4056 single-cell module. Use balance charging, attend charging, and charge off the robot on a nonflammable surface. Include a cell-voltage alarm or suitable protection because the current firmware does not monitor the battery.

## Voltage rails

Battery -> main switch -> two parallel regulator inputs:

1. Existing LM2596 set and measured at 5.0 V -> Nano 5V, sensor +5V, TB6612 VCC. Use shared ground. Allow at least 0.5 A logic-rail capacity; array alone is specified around 120 mA.
2. Additional low-dropout regulator set to 6.0 V -> TB6612 VM -> motors. Design target at least 2 A continuous and suitable start-up transients, subject to measured motor current and driver limits. Verify it maintains regulation across the chosen 2S operating range. A generic advertised '3 A' board may not deliver that continuously.

Example well-documented motor regulator: Pololu D24V22F6 6 V / nominal 2.5 A: https://www.pololu.com/product/2859 . Likely a more expensive option; compare local low-dropout equivalents using real current/thermal specifications. Avoid using the existing LM2596 for a constant 6 V motor rail over the whole 2S discharge range; its dropout can cause output sag as battery voltage falls.

A cheaper commissioning alternative is to run motors below their rated voltage on a properly sized 5 V motor supply; speed will be reduced. Keeping logic separately regulated helps avoid motor-start resets. Never connect 8.4 V directly to the 6 V motors as the default build.

Also obtain: matching battery connector, insulated power wire, small ball caster/rear support with known mounted height, M3 hardware/spacers, and motor-noise suppression capacitors. Final capacitor/fuse ratings and regulator selection depend on the completed power design.

Sources: https://robu.in/product-category/2-cell-lipo-7-4v-8-4v/ ; https://robu.in/product-category/2-cell-7-4v8-4v-bonka-li-po-battery-lithium-polymer-battery-packs/ ; https://robu.in/product-category/htrc-charger-discharger/ ; https://robu.in/product-category/skyrc-chargerdischarger-and-accessories/ ; https://robu.in/wp-content/uploads/2015/08/4511-E3-Instruction-Manual.pdf ; https://www.ti.com/lit/ds/symlink/lm2596.pdf
