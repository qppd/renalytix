# Renalytix — uACR Computation & Classification

## Inputs

- **Albumin** reading from the InSight strip → semi-quantitative **mg/L**
  (or mg/dL, depending on the strip's chart — confirm from the insert).
- **Creatinine** reading from the same strip → semi-quantitative **mg/dL**.
- Both are *category intervals*, not point values. The firmware tracks each
  as a `[low, high]` range.

## Core formula

```
uACR (mg/g) = Albumin(mg/L) / [ Creatinine(mg/dL) ]        (mg/L ÷ mg/dL)
```

Because 1 mg/dL creatinine = 10 mg/L, using albumin in mg/L and creatinine in
mg/dL gives uACR directly in **mg/g** (mg albumin per gram creatinine) when
the strip reports albumin in mg/dL as well — **verify the strip's units
first**. The formula in the spec:

```
uACR (mg/g) = Albumin (mg/L) / [ Creatinine (mg/L) / 1000 ]
```
is algebraically identical to `Albumin(mg/L) / Creatinine(mg/dL)` when
`Creatinine(mg/L) = 10 × Creatinine(mg/dL)`.

## Range arithmetic (do not force a single number)

Because the inputs are intervals, uACR is an **interval**:

```
uACR_low  = Albumin_low  / Creatinine_high   (most conservative)
uACR_high = Albumin_high / Creatinine_low
```

If `Creatinine_low == 0` (diluted specimen / negative creatinine), the ratio
is undefined → report **"Diluted specimen — uACR indeterminate"**, do not
emit an infinity.

If the interval `uACR_low..uACR_high` overlaps two classification buckets,
report the overlap and mark the result **indeterminate** rather than picking
one.

## Classification (A1 / A2 / A3)

Standard uACR cut-offs (mg/g):

| Class | uACR range | Meaning |
|-------|-----------|---------|
| A1 | < 30 | Normal–mildly increased |
| A2 | 30 – 300 | Moderately increased |
| A3 | > 300 | Severely increased |

Apply to the uACR interval:
- If the whole interval is inside one class → that class.
- If it straddles a boundary → report both adjacent classes +
  `INDETERMINATE (straddles A1/A2)` and the uncertainty.
- If uACR_low ≤ 30 ≤ uACR_high → "A1 or A2 — indeterminate at 30 mg/g".

## Albumin / creatinine category reporting

Report the **semi-quantitative category** (trace / 1+ / 2+ / 3+, or the
mg ranges from the strip) alongside the computed uACR. Never present a
single precise concentration when the strip only resolves a category.

## Output record (written to MicroSD / web dashboard)

```
timestamp, albumin_cat, albumin_mgL[low,high], creatinine_cat,
creatinine_mgdL[low,high], uacr_mgg[low,high], acr_class,
indeterminate_flag, diluted_flag, calibration_version
```

## Safety / clinical note

This device is **semi-quantitative** and is a *screening / trend tool*,
**not** a diagnostic laboratory result. uACR intervals and A-class
assignments are advisory. Confirm any clinically significant reading with a
laboratory reference method.
