// Fill out your copyright notice in the Description page of Project Settings.

#include "ThrowableFactory.h"
#include "SimulatedThrowableBase.h"
#include "Engine/World.h"
ASimulatedThrowableBase* UThrowableFactory::SpawnThrowableByType(
	UObject* WorldContextObject,
	const UThrowableRegistryAsset* Registry,
	EThrowableType Type,
	const FTransform& SpawnTransform,
	AActor* OwnerActor,
	APawn* InstigatorPawn
)
{
	// 没注册表就无法按类型查定义
	if (!Registry)
	{
		return nullptr;
	}

	const FThrowableDefinition* Definition = Registry->FindDefinition(Type);
	if (!Definition)
	{
		return nullptr;
	}

	// 找到定义后，统一走“按定义生成”
	return SpawnThrowableByDefinition(
		WorldContextObject,
		*Definition,
		SpawnTransform,
		OwnerActor,
		InstigatorPawn
	);
}

ASimulatedThrowableBase* UThrowableFactory::SpawnThrowableByDefinition(
	UObject* WorldContextObject,
	const FThrowableDefinition& Definition,
	const FTransform& SpawnTransform,
	AActor* OwnerActor,
	APawn* InstigatorPawn
)
{
	// 没上下文对象 or 没类，无法生成
	if (!WorldContextObject || !Definition.ThrowableClass)
	{
		return nullptr;
	}

	UWorld* World = WorldContextObject->GetWorld();
	if (!World)
	{
		return nullptr;
	}

	// 统一设置 Spawn 参数
	FActorSpawnParameters SpawnParams;

	// Owner：逻辑所有者
	SpawnParams.Owner = OwnerActor;

	// Instigator：发起这个行为的 Pawn
	SpawnParams.Instigator = InstigatorPawn;

	// AlwaysSpawn：不因为碰撞问题阻止生成
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	// 从 Transform 中拆出位置和旋转
	const FVector SpawnLocation = SpawnTransform.GetLocation();
	const FRotator SpawnRotation = SpawnTransform.GetRotation().Rotator();

	// 真正生成 Actor
	ASimulatedThrowableBase* Throwable = World->SpawnActor<ASimulatedThrowableBase>(
		Definition.ThrowableClass,
		SpawnLocation,
		SpawnRotation,
		SpawnParams
	);

	return Throwable;
}