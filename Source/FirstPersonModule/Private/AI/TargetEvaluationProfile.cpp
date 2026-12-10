// Copyrighted : Modfest Studios 2025-2026


#include "AI/TargetEvaluationProfile.h"

UTargetEvaluationProfile::UTargetEvaluationProfile()
{
    Distance.bEnabled = true;
    Distance.Response.GetRichCurve()->AddKey(0, 1);
    Distance.Response.GetRichCurve()->AddKey(2400, 0);
    ObservedHealth.Response.GetRichCurve()->AddKey(0, 1);
    ObservedHealth.Response.GetRichCurve()->AddKey(1, 0);
    Confidence.Response.GetRichCurve()->AddKey(0, 0);
    Confidence.Response.GetRichCurve()->AddKey(1, 1);
}

