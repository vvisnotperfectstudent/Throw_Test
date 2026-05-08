// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "ThrowableRegistryAsset.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "ThrowableFactory.generated.h"

/**
 * 
 */
UCLASS()
class TEST3_API UThrowableFactory : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()
	/**
	 * 按“类型”生成。
	 *
	 * 步骤：
	 * 1. 从注册表里找到对应定义
	 * 2. 再调用 SpawnThrowableByDefinition()
	 */
public:
	UFUNCTION(BlueprintCallable, Category = "Throwable", meta = (WorldContext = "WorldContextObject"))
	static ASimulatedThrowableBase* SpawnThrowableByType(
		UObject* WorldContextObject,
		const UThrowableRegistryAsset* Registry,
		EThrowableType Type,
		const FTransform& SpawnTransform,
		AActor* OwnerActor,
		APawn* InstigatorPawn
	);

	/**
	 * 按“单条定义”直接生成。
	 *
	 * @param WorldContextObject 用于拿到 World
	 * @param Definition 要使用的投掷物定义
	 * @param SpawnTransform 生成位置和旋转
	 * @param OwnerActor 所有者
	 * @param InstigatorPawn 触发者/发起者
	 */
	UFUNCTION(BlueprintCallable, Category = "Throwable", meta = (WorldContext = "WorldContextObject"))
	static ASimulatedThrowableBase* SpawnThrowableByDefinition(
		UObject* WorldContextObject,
		const FThrowableDefinition& Definition,
		const FTransform& SpawnTransform,
		AActor* OwnerActor,
		APawn* InstigatorPawn
	);
};
