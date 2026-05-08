// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ThrowableRegistryAsset.h"
#include "ThrowableLauncherComponent.generated.h"
class ASimulatedThrowableBase;

/**
 * 投掷发射组件。
 *
 * 这是角色上的“通用投掷接口”核心。
 *
 * 为什么要单独做一个组件，而不是把逻辑全写在角色里：
 * 1. 角色类会变得非常臃肿
 * 2. AI、NPC、敌人如果也要扔东西，就很难复用
 * 3. 组件化以后，谁挂了这个组件，谁就具备投掷能力
 *
 * 它负责：
 * - 当前装备的是哪一种投掷物
 * - 根据注册表查配置
 * - 计算生成点和初速度
 * - 调用工厂生成投掷物
 * - 调用 LaunchThrowable()
 */

UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class TEST3_API UThrowableLauncherComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	// Sets default values for this component's properties
	UThrowableLauncherComponent();
	/** 设置当前装备的投掷物类型 */
	UFUNCTION(BlueprintCallable, Category = "Throwable")
	void SetCurrentThrowableType(EThrowableType NewType);

	/** 获取当前装备类型 */
	UFUNCTION(BlueprintCallable, Category = "Throwable")
	EThrowableType GetCurrentThrowableType() const { return CurrentThrowableType; }

	/** 投掷当前装备的投掷物 */
	UFUNCTION(BlueprintCallable, Category = "Throwable")
	ASimulatedThrowableBase* ThrowCurrentThrowable();

	/** 不改变当前装备状态，直接指定类型扔一次 */
	UFUNCTION(BlueprintCallable, Category = "Throwable")
	ASimulatedThrowableBase* ThrowThrowableByType(EThrowableType InType);

protected:
	virtual void BeginPlay() override;

	/**
	 * 根据投掷物定义，构建发射参数。
	 *
	 * 输出内容：
	 * - OutSpawnTransform：在哪里生成，朝哪个方向
	 * - OutInitialVelocity：初速度是多少
	 *
	 * 这是“发射组件”最关键的辅助函数之一。
	 */
	bool BuildThrowParams(
		const FThrowableDefinition& Definition,
		FTransform& OutSpawnTransform,
		FVector& OutInitialVelocity
	) const;

protected:
	/**
	 * 投掷物注册表。
	 *
	 * 组件会从这里查：
	 * - 当前类型对应哪个类
	 * - 默认速度是多少
	 * - 用哪个 Socket 发射
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Throwable")
	TObjectPtr<UThrowableRegistryAsset> Registry;

	/** 当前装备/当前选中的投掷物类型 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Throwable")
	EThrowableType CurrentThrowableType = EThrowableType::Bottle;

	/**
	 * 如果定义里没有写 SpawnSocketName，
	 * 就退回使用这个默认 Socket。
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Throwable")
	FName DefaultSpawnSocketName = TEXT("hand_r_socket");

	/** 是否绘制简单的投掷方向调试箭头 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Throwable|Debug")
	bool bDebugThrow = true;

public:
	// Called every frame
};
