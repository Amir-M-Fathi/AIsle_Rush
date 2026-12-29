#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "AisleBubbleFX.generated.h"

class UPointLightComponent;
class UStaticMeshComponent;
class UMaterialInstanceDynamic;
class UStaticMesh;
class UMaterialInterface;

struct FAisleBubbleVisual
{
	TWeakObjectPtr<UStaticMeshComponent> Shell;
	TWeakObjectPtr<UPointLightComponent> Light;
	TWeakObjectPtr<UMaterialInstanceDynamic> Material;
	float Start = 0.f;
	float LastImpact = -100.f;
	float End = -1.f;
};

UCLASS()
class AISLE_RUSH_API UAisleBubbleFX : public UTickableWorldSubsystem
{
	GENERATED_BODY()
public:
	UAisleBubbleFX();
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual TStatId GetStatId() const override;

private:
	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> Sphere;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> ShieldMaterial;

	TMap<TWeakObjectPtr<AActor>, FAisleBubbleVisual> Active;
	void Release(AActor* Player, FAisleBubbleVisual& Visual);

	UFUNCTION()
	void OnBubbleContact(AActor* SelfActor, AActor* OtherActor, FVector NormalImpulse, const FHitResult& Hit);
};
