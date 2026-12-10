#pragma once

#include "CoreMinimal.h"

class UMaterialInterface;
class UMaterialInstanceDynamic;
class UPrimitiveComponent;
class UStaticMesh;
class USoundBase;
class USoundAttenuation;
class UObject;

/**
 * Small helpers for the placeholder art used by the hunt slice.
 * Assets are looked up by path at runtime so the C++ still runs (with
 * engine fallbacks) before the content exists.
 */
namespace ABAssets
{
	/** Lit master material: BaseColor = VertexColor * "Color", Emissive = "Emissive". */
	inline const TCHAR* MasterMaterialPath = TEXT("/Game/ApeBelow/Materials/M_AB_Master.M_AB_Master");

	APEBELOW_API UStaticMesh* LoadMesh(const TCHAR* Path);
	APEBELOW_API USoundBase* LoadSound(const TCHAR* Path);

	/** Engine basic shapes: Sphere, Cube, Cylinder, Cone (100 cm across). */
	APEBELOW_API UStaticMesh* BasicShape(const TCHAR* Name);

	/** Gives the component a dynamic instance of the master material in these colors. */
	APEBELOW_API UMaterialInstanceDynamic* ApplyColor(UPrimitiveComponent* Component, const FLinearColor& Color, const FLinearColor& Emissive = FLinearColor::Black);

	/**
	 * Materials for a mesh that may have been swapped in through DA_GameContent:
	 * Override set -> use it on every slot. Otherwise, if the mesh uses our master material (or none),
	 * tint it with Color/Emissive; if it came with its own materials (imported textures), keep those.
	 */
	APEBELOW_API void ApplyMaterials(UPrimitiveComponent* Component, UMaterialInterface* Override, const FLinearColor& Color, const FLinearColor& Emissive = FLinearColor::Black);

	/** A simple distance falloff for spatial one-shots and loops. */
	APEBELOW_API USoundAttenuation* MakeAttenuation(UObject* Outer, float FalloffDistance, float InnerRadius = 200.f);
}
