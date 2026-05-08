// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "SimulatedThrowableBase.h"
#include "BottleThrowable.generated.h"
/**
 * 瓶子投掷物子类。
 *
 * 它的设计目标是：
 * 1. 飞行中有翻滚感
 * 2. 撞墙后可以反弹一次
 * 3. 反弹后旋转方向会反过来
 * 4. 最终落地必须“立住”
 *
 * 也就是说，它比基类多了一个非常明确的约束：
 * “最后姿态不是随便落下，而是必须是一个可控的站立姿态”
 */
UCLASS(Blueprintable)
class TEST3_API ABottleThrowable : public ASimulatedThrowableBase
{
	GENERATED_BODY()
public:
	ABottleThrowable();

protected:
	/**
	 * 判断当前表面是否允许反弹。
	 *
	 * 瓶子的规则：
	 * - 地面不反弹，直接落地
	 * - 墙面在次数允许时可反弹
	 */
	virtual bool CanBounceOnSurface(const FHitResult& Hit, const FVector& ImpactVelocity, int32 CurrentBounceCount) const override;

	/**
	 * 瓶子的反弹速度规则。
	 *
	 * 和基类相比，通常会更“笨重”，
	 * 所以切向衰减更明显，法向反弹系数也不会太高。
	 */
	virtual FVector ComputeBounceVelocity(const FVector& ImpactVelocity, const FVector& HitNormal) const override;

	/**
	 * 瓶子最终落地姿态。
	 *
	 * 核心目标：
	 * 瓶子最终必须立住。
	 */
	virtual FQuat ComputeTargetLandingQuat(const FVector& SurfaceNormal, const FVector& FinalVelocity) const override;

	/**
	 * 反弹时瓶子的视觉旋转规则。
	 *
	 * 瓶子这里采用“反向旋转 + 衰减”的方式。
	 */
	virtual void HandleBounceSpin() override;

	/** 落地后，瓶子停止旋转 */
	virtual void OnLanded() override;

protected:
	/**
	 * true ：瓶子 Up 对齐地面法线
	 * false：瓶子永远世界竖直
	 *
	 * 如果场景里有斜坡，并且你希望瓶子也能“顺着坡面立住”，就开 true。
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bottle")
	bool bAlignUpToGroundNormal = true;

	/**
	 * 当最终速度太小，没法从“速度方向”推导前向时，
	 * 用这个向量当默认前向。
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bottle")
	FVector FallbackForward = FVector::ForwardVector;

	/** 瓶子的法向反弹系数 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bottle")
	float BottleRestitution = 0.38f;

	/** 瓶子的切向速度衰减 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bottle")
	float BottleTangentDamping = 0.76f;
};
