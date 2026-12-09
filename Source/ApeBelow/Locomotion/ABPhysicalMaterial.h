#pragma once

#include "CoreMinimal.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "ABPhysicalMaterial.generated.h"

/**
 * Ape Below surface properties. Create Physical Material assets of this class
 * (e.g. PM_ClimbableRock) and assign them to meshes or materials.
 */
UCLASS(BlueprintType)
class APEBELOW_API UABPhysicalMaterial : public UPhysicalMaterial
{
	GENERATED_BODY()

public:
	/** Holding grip on this surface latches the hand in place. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ape Below")
	bool bClimbable = false;
};
