// Fill out your copyright notice in the Description page of Project Settings.


#include "BottleThrowable.h"


ABottleThrowable::ABottleThrowable()
{
	// 瓶子通常只需要 1 次有效反弹
	MaxBounceCount = 1;

	// 让飞行中翻滚感更明显一些
	InitialSpinSpeedDeg = 780.f;

	// 反弹后旋转衰减
	SpinBounceDamping = 0.70f;

	// 多给一点末端收姿态时间，
	// 这样“立住”的过程看起来更自然，不会最后一帧突然掰正。
	SettleDuration = 0.25f;
}

bool ABottleThrowable::CanBounceOnSurface(const FHitResult& Hit, const FVector& ImpactVelocity, int32 CurrentBounceCount) const
{
	// 如果是地面，瓶子不再反弹，直接准备最终落地
	if (Hit.Normal.Z >= FloorNormalZ)
	{
		return false;
	}

	// 不是地面，就按最大反弹次数控制
	return CurrentBounceCount < MaxBounceCount;
}

FVector ABottleThrowable::ComputeBounceVelocity(const FVector& ImpactVelocity, const FVector& HitNormal) const
{
	// -------------------------------------------------------
	// 瓶子反弹规则：
	// - 法向反弹较弱
	// - 切向衰减较明显
	// 这样看起来更像“硬质但不太弹”的物体
	// -------------------------------------------------------

	const FVector N = HitNormal.GetSafeNormal();
	const float DotVN = FVector::DotProduct(ImpactVelocity, N);

	const FVector NormalComp = N * DotVN;
	const FVector TangentComp = ImpactVelocity - NormalComp;

	return (-NormalComp * BottleRestitution) + (TangentComp * BottleTangentDamping);
}

FQuat ABottleThrowable::ComputeTargetLandingQuat(const FVector& SurfaceNormal, const FVector& FinalVelocity) const
{
	// -------------------------------------------------------
	// 瓶子的最终目标：立住
	//
	// 这里我们要构造一个旋转，使得：
	// - Z 轴（Up）朝上 / 朝地面法线
	// - X 轴（Forward）尽量取最终速度在地面上的投影方向
	//
	// 这样就能得到一个既“立住”又“方向合理”的姿态。
	// -------------------------------------------------------

	const FVector Up = bAlignUpToGroundNormal ? SurfaceNormal.GetSafeNormal() : FVector::UpVector;

	// 先尝试用最终速度在地面平面上的投影来作为前向
	FVector Forward = FVector::VectorPlaneProject(FinalVelocity, Up).GetSafeNormal();

	// 如果最终速度几乎没了，说明这个方向不可靠，就退回默认前向
	if (Forward.IsNearlyZero())
	{
		Forward = FVector::VectorPlaneProject(FallbackForward, Up).GetSafeNormal();
	}

	// 再不行就强行给一个默认前向
	if (Forward.IsNearlyZero())
	{
		Forward = FVector::ForwardVector;
	}

	// 约定模型的“站立”方向是：
	// X = 前
	// Z = 上
	return FRotationMatrix::MakeFromXZ(Forward, Up).ToQuat().GetNormalized();
}

void ABottleThrowable::HandleBounceSpin()
{
	// 瓶子的视觉规则：
	// 撞墙之后反向旋转，同时衰减转速
	CurrentSpinSpeedDeg = -CurrentSpinSpeedDeg * SpinBounceDamping;
}

void ABottleThrowable::OnLanded()
{
	// 完全落地后，停止旋转
	CurrentSpinSpeedDeg = 0.f;
}