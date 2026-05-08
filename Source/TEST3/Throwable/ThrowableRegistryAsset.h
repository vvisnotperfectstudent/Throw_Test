// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "ThrowableRegistryAsset.generated.h"

class ASimulatedThrowableBase;
UENUM(BlueprintType)
enum class EThrowableType : uint8
{
	None	UMETA(DisplayName = "None"),
	Bottle UMETA(DisplayName = "Bottle"),
	Grenade UMETA(DisplayName = "Grenade"),
	Potion  UMETA(DisplayName = "Potion")
};
/**
 * 单个投掷物的配置定义。
 *
 * 这个结构体只管“数据”，不管“行为”。
 * 也就是说，它只描述：
 * - 这个类型对应哪个类
 * - 从哪个 Socket 发射
 * - 默认前推多少
 * - 默认初速度是多少
 *
 * 真正的逻辑，例如：
 * - 如何求反弹轨迹
 * - 如何播放飞行
 * - 如何末端收姿态
 * 都不应该放在这里，而是放在投掷物基类/子类中。
 */
USTRUCT(BlueprintType)
struct FThrowableDefinition
{
	GENERATED_BODY()

	/** 当前这条配置对应的投掷物类型 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Throwable")
	EThrowableType Type = EThrowableType::None;

	/**
	 * 对应生成的投掷物 Actor 类。
	 *
	 * 例如：
	 * - Bottle -> ABottleThrowable
	 * - Grenade -> AGrenadeThrowable
	 *
	 * 这里用的是 TSubclassOf<ASimulatedThrowableBase>，
	 * 说明所有投掷物类都必须继承自我们的模拟投掷物基类。
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Throwable")
	TSubclassOf<ASimulatedThrowableBase> ThrowableClass;

	/**
	 * 从角色的哪个 Socket 发射。
	 *
	 * 常见例子：
	 * - hand_r_socket
	 * - weapon_socket
	 *
	 * 如果这里为空，代码里会退回到发射组件的 DefaultSpawnSocketName。
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Throwable")
	FName SpawnSocketName = NAME_None;

	/**
	 * 在 Socket 的基础上，再沿瞄准方向向前偏移多少。
	 *
	 * 作用：
	 * 防止生成点太贴近手掌/身体，看起来像卡在角色模型里。
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Throwable")
	float ForwardOffset = 0.f;

	/**
	 * 在 Socket 的基础上，再额外向上偏移多少。
	 *
	 * 作用：
	 * 可以微调生成点高度，让投掷物从更合理的位置飞出去。
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Throwable")
	float UpOffset = 0.f;

	/**
	 * 前向发射速度。
	 *
	 * 最终初速度通常是：
	 * AimForward * LaunchSpeed + (0,0,VerticalBoost)
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Throwable")
	float LaunchSpeed = 1200.f;

	/**
	 * 额外向上的速度补偿。
	 *
	 * 这个值越大，起手抛物线越“抬头”。
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Throwable")
	float VerticalBoost = 200.f;

	/**
	 * 是否优先使用 Controller 的 ControlRotation 作为投掷朝向。
	 *
	 * 在第三人称游戏里，经常会出现：
	 * - 角色身体朝向一个方向
	 * - 镜头/准星朝向另一个方向
	 *
	 * 如果希望“准星朝哪扔哪”，通常就要开这个。
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Throwable")
	bool bUseControlRotation = true;
};
/**
 * 投掷物注册表 Data Asset。
 *
 * 这是整个系统的“配置中心”。
 * 它负责把：
 * - EThrowableType
 * 映射到：
 * - 具体类
 * - 速度参数
 * - 发射 Socket
 *
 * 角色和发射组件只知道“我要扔 Bottle”，
 * 但真正 Bottle 对应哪个类、默认速度是多少，都由这里来决定。
 */
UCLASS(BlueprintType)
class TEST3_API UThrowableRegistryAsset : public UDataAsset
{
	GENERATED_BODY()
public:
	/** 所有投掷物定义的列表 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Throwable")
	TArray<FThrowableDefinition> Definitions;

	/**
	 * 根据投掷物类型查找对应定义。
	 *
	 * @param InType 想查找的投掷物类型
	 * @return 找到则返回指针，没找到返回 nullptr
	 */
	const FThrowableDefinition* FindDefinition(EThrowableType InType) const
	{
		for (const FThrowableDefinition& Def : Definitions)
		{
			if (Def.Type == InType)
			{
				return &Def;
			}
		}
		return nullptr;
	}
	
};
