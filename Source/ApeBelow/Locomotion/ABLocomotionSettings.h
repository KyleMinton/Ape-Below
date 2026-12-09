#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Locomotion/ABLocomotionTypes.h"
#include "ABLocomotionSettings.generated.h"

/**
 * Data Asset holding all locomotion tuning (create one: DA_LocomotionSettings).
 * Values are read every frame, so edits during Play take effect immediately.
 * The server will use the same asset to validate movement (Phase 2).
 */
UCLASS(BlueprintType)
class APEBELOW_API UABLocomotionSettings : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Locomotion", meta = (ShowOnlyInnerProperties))
	FABLocomotionParams Params;
};
