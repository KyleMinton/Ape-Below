#include "Game/ABAssets.h"
#include "ApeBelow.h"

#include "Components/PrimitiveComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/Material.h"
#include "Materials/MaterialInterface.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"

UStaticMesh* ABAssets::LoadMesh(const TCHAR* Path)
{
	UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Mesh)
	{
		UE_LOG(LogApeBelow, Verbose, TEXT("Mesh not found: %s"), Path);
	}
	return Mesh;
}

USoundBase* ABAssets::LoadSound(const TCHAR* Path)
{
	USoundBase* Sound = LoadObject<USoundBase>(nullptr, Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Sound)
	{
		UE_LOG(LogApeBelow, Verbose, TEXT("Sound not found: %s"), Path);
	}
	return Sound;
}

UStaticMesh* ABAssets::BasicShape(const TCHAR* Name)
{
	return LoadMesh(*FString::Printf(TEXT("/Engine/BasicShapes/%s.%s"), Name, Name));
}

UMaterialInstanceDynamic* ABAssets::ApplyColor(UPrimitiveComponent* Component, const FLinearColor& Color, const FLinearColor& Emissive)
{
	if (!Component)
	{
		return nullptr;
	}

	UMaterialInterface* Master = LoadObject<UMaterialInterface>(nullptr, MasterMaterialPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
	UMaterialInterface* Base = Master;
	// Keep a material instance of the master (e.g. MI_Cave with a texture set) as the parent.
	UMaterialInterface* Current = Component->GetMaterial(0);
	if (Master && Current && Current->GetBaseMaterial() == Master->GetBaseMaterial())
	{
		Base = Current;
	}
	const bool bMaster = Base != nullptr;
	if (!Base)
	{
		Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	}
	if (!Base)
	{
		return nullptr;
	}

	UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Base, Component);
	MID->SetVectorParameterValue(TEXT("Color"), Color);
	if (bMaster)
	{
		MID->SetVectorParameterValue(TEXT("Emissive"), Emissive);
	}

	const int32 NumMaterials = FMath::Max(1, Component->GetNumMaterials());
	for (int32 i = 0; i < NumMaterials; ++i)
	{
		Component->SetMaterial(i, MID);
	}
	return MID;
}

void ABAssets::ApplyMaterials(UPrimitiveComponent* Component, UMaterialInterface* Override, const FLinearColor& Color, const FLinearColor& Emissive)
{
	if (!Component)
	{
		return;
	}
	if (Override)
	{
		for (int32 i = 0; i < FMath::Max(1, Component->GetNumMaterials()); ++i)
		{
			Component->SetMaterial(i, Override);
		}
		return;
	}
	UMaterialInterface* Master = LoadObject<UMaterialInterface>(nullptr, MasterMaterialPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
	UMaterialInterface* Current = Component->GetMaterial(0);
	const bool bOurs = !Current
		|| Current == UMaterial::GetDefaultMaterial(MD_Surface)
		|| Current->GetPathName().StartsWith(TEXT("/Engine/BasicShapes/"))
		|| (Master && Current->GetBaseMaterial() == Master->GetBaseMaterial());
	if (bOurs)
	{
		ApplyColor(Component, Color, Emissive);
	}
}

USoundAttenuation* ABAssets::MakeAttenuation(UObject* Outer, float FalloffDistance, float InnerRadius)
{
	USoundAttenuation* Att = NewObject<USoundAttenuation>(Outer);
	Att->Attenuation.bAttenuate = true;
	Att->Attenuation.bSpatialize = true;
	Att->Attenuation.AttenuationShape = EAttenuationShape::Sphere;
	Att->Attenuation.AttenuationShapeExtents = FVector(InnerRadius, 0.f, 0.f);
	Att->Attenuation.FalloffDistance = FalloffDistance;
	Att->Attenuation.DistanceAlgorithm = EAttenuationDistanceModel::NaturalSound;
	return Att;
}
