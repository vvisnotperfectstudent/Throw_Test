// Fill out your copyright notice in the Description page of Project Settings.


#include "SimulatedThrowableBase.h"


#include "Components/StaticMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "Math/RotationMatrix.h"

// Sets default values
ASimulatedThrowableBase::ASimulatedThrowableBase()
{
	PrimaryActorTick.bCanEverTick = true;

	// 创建根组件
	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	SetRootComponent(SceneRoot);

	// 创建可视网格
	VisualMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("VisualMesh"));
	VisualMesh->SetupAttachment(SceneRoot);

	// 这套系统是“伪物理 + 手动驱动”，
	// 所以这里不使用真实刚体模拟。
	VisualMesh->SetSimulatePhysics(false);
	VisualMesh->SetEnableGravity(false);

	// 飞行中的碰撞检测由代码里的 Sweep 来做，
	// 因此默认关闭网格自身碰撞，避免双重逻辑干扰。
	VisualMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}
void ASimulatedThrowableBase::BeginPlay()
{
	Super::BeginPlay();
}
void ASimulatedThrowableBase::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	// 每帧都由这里统一推进播放
	UpdatePlayback(DeltaTime);
}
void ASimulatedThrowableBase::LaunchThrowable(const FVector& StartLocation, const FVector& InitialVelocity)
{
	// 先把 Actor 放到起点
	SetActorLocation(StartLocation);

	// ---------------------------
	// 重置所有运行时状态
	// ---------------------------

	State = ESimulatedThrowableState::Idle;
	PlaybackTime = 0.f;
	TotalPathTime = 0.f;
	NextBounceIndex = 0;

	PathPoints.Reset();
	BounceTimes.Reset();

	// 自由旋转从当前旋转开始
	CurrentFreeSpinQuat = GetActorQuat();

	// 当前转速恢复到初始值
	CurrentSpinSpeedDeg = InitialSpinSpeedDeg;

	// ---------------------------
	// 先离线求解整条轨迹
	// ---------------------------
	if (!SolveTrajectory(StartLocation, InitialVelocity))
	{
		// 求解失败则直接返回，不进入 Flying
		return;
	}

	// 求解成功后，正式进入 Flying
	SetActorLocationAndRotation(StartLocation, CurrentFreeSpinQuat);
	State = ESimulatedThrowableState::Flying;
}
bool ASimulatedThrowableBase::SolveTrajectory(const FVector& StartLocation, const FVector& InitialVelocity)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}

	// 重力向量
	const FVector Gravity(0.f, 0.f, GravityZ);

	// 当前状态变量
	FVector CurrentPos = StartLocation;
	FVector CurrentVel = InitialVelocity;
	float CurrentTime = 0.f;
	int32 CurrentBounceCount = 0;

	// 记录起点
	PathPoints.Emplace(CurrentPos, CurrentVel, CurrentTime, false);

	// 循环离线模拟，直到超时或落地
	while (CurrentTime < MaxSimTime)
	{
		// 当前这小步的时长
		const float Step = FMath::Min(SimStep, MaxSimTime - CurrentTime);

		// ---------------------------------------------
		// 先用匀加速位移公式预测这一小步结束时的位置：
		// x = x0 + v*t + 0.5*a*t^2
		// ---------------------------------------------
		const FVector PredictedPos =
			CurrentPos +
			CurrentVel * Step +
			0.5f * Gravity * Step * Step;

		// 这一步用球扫而不是直接 SetActorLocation，
		// 因为我们想知道中间是否撞墙/撞地。
		FHitResult Hit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(SimulatedThrowableSweep), false, this);
		const FCollisionShape Shape = FCollisionShape::MakeSphere(TraceRadius);

		const bool bHit = World->SweepSingleByChannel(
			Hit,
			CurrentPos,
			PredictedPos,
			FQuat::Identity,
			TraceChannel,
			Shape,
			Params
		);

		// -------------------------------------------------------
		// 没有碰撞：说明这一小步是安全的，正常推进位置和速度
		// -------------------------------------------------------
		if (!bHit)
		{
			// 匀加速：v = v0 + a*t
			CurrentVel += Gravity * Step;

			// 位置推进到预测点
			CurrentPos = PredictedPos;

			// 时间推进
			CurrentTime += Step;

			// 记录这个新的轨迹点
			PathPoints.Emplace(CurrentPos, CurrentVel, CurrentTime, false);
			continue;
		}

		// -------------------------------------------------------
		// 发生碰撞：
		// Hit.Time 是 0~1，表示在这一步中撞击发生的比例位置。
		// -------------------------------------------------------
		const float HitDt = Step * Hit.Time;

		// 计算碰撞瞬间的速度
		const FVector ImpactVel = CurrentVel + Gravity * HitDt;

		// 时间推进到碰撞那一刻
		CurrentTime += HitDt;

		const FVector ImpactPoint = Hit.Location;

		// 是否视为地面
		const bool bIsFloor = Hit.Normal.Z >= FloorNormalZ;

		// 当前是否允许反弹，由子类决定
		const bool bCanBounce = CanBounceOnSurface(Hit, ImpactVel, CurrentBounceCount);

		// -------------------------------------------------------
		// 情况 A：撞到地面，或者速度已经足够小
		// 直接视为最终落地
		// -------------------------------------------------------
		if (bIsFloor || ImpactVel.Size() <= StopSpeedThreshold)
		{
			FinalHitNormal = Hit.Normal.GetSafeNormal();
			FinalVelocityBeforeLanding = ImpactVel;

			// 最终落地位置加一个高度偏移，
			// 用来修正模型 Pivot 不在底部的问题。
			FinalLandingLocation = Hit.Location + Hit.Normal * LandingHeightOffset;

			// 把最终落地点也加入轨迹
			PathPoints.Emplace(FinalLandingLocation, ImpactVel, CurrentTime, false);

			// 预先算好最终落地目标姿态
			TargetLandingQuat = ComputeTargetLandingQuat(FinalHitNormal, FinalVelocityBeforeLanding);

			// 总轨迹时长到此结束
			TotalPathTime = CurrentTime;

			if (bDrawDebug)
			{
				DebugDrawTrajectory();
			}

			return PathPoints.Num() >= 2;
		}

		// -------------------------------------------------------
		// 情况 B：不是地面，并且允许反弹
		// -------------------------------------------------------
		if (bCanBounce)
		{
			// 把这次撞击点记录为反弹点
			PathPoints.Emplace(ImpactPoint, ImpactVel, CurrentTime, true);

			// 保存反弹发生的时间，用于播放阶段切换旋转规则
			BounceTimes.Add(CurrentTime);

			// 由子类/基类规则算出新的反弹速度
			CurrentVel = ComputeBounceVelocity(ImpactVel, Hit.Normal);

			// 稍微沿法线推出一点，避免下一步仍然处于墙体内
			CurrentPos = ImpactPoint + Hit.Normal * SurfacePushOut;

			++CurrentBounceCount;
			continue;
		}

		// -------------------------------------------------------
		// 情况 C：不是地面，但又不允许反弹
		//
		// 这里不直接“停在墙上”，
		// 因为像瓶子这种物体，撞到墙后通常应该沿墙面往下掉，
		// 最后继续落到地面，而不是卡在空中。
		// -------------------------------------------------------
		{
			const FVector SurfaceNormal = Hit.Normal.GetSafeNormal();

			// 把当前速度投影到表面切平面上，
			// 相当于“去掉法向撞击”，保留一点沿表面的滑移速度。
			FVector SlideVelocity = FVector::VectorPlaneProject(ImpactVel, SurfaceNormal) * 0.35f;

			// 如果切向速度还带有明显向上的分量，就削弱它，
			// 防止物体“沿墙往上爬”。
			if (SlideVelocity.Z > 0.f)
			{
				SlideVelocity.Z *= 0.25f;
			}

			// 如果切向速度已经很小了，就额外给一点向下速度，
			// 确保它能尽快掉到地面，不会长时间悬在墙边。
			if (SlideVelocity.SizeSquared() < FMath::Square(30.f))
			{
				SlideVelocity += FVector(0.f, 0.f, -80.f);
			}

			// 这个碰撞点也加入轨迹，但它不是反弹点
			PathPoints.Emplace(ImpactPoint, ImpactVel, CurrentTime, false);

			CurrentPos = ImpactPoint + Hit.Normal * SurfacePushOut;
			CurrentVel = SlideVelocity;
			continue;
		}
	}

	// -------------------------------------------------------
	// 超时兜底：
	// 如果一直没真正落地，就把当前状态视作最终结果。
	// -------------------------------------------------------
	FinalHitNormal = FVector::UpVector;
	FinalVelocityBeforeLanding = CurrentVel;
	FinalLandingLocation = CurrentPos;

	PathPoints.Emplace(FinalLandingLocation, CurrentVel, CurrentTime, false);

	TargetLandingQuat = ComputeTargetLandingQuat(FinalHitNormal, FinalVelocityBeforeLanding);
	TotalPathTime = CurrentTime;

	if (bDrawDebug)
	{
		DebugDrawTrajectory();
	}

	return PathPoints.Num() >= 2;
}
bool ASimulatedThrowableBase::CanBounceOnSurface(const FHitResult& Hit, const FVector& ImpactVelocity, int32 CurrentBounceCount) const
{
	// 基类默认策略：
	// 只要没有超过最大反弹次数，就允许反弹。
	return CurrentBounceCount < MaxBounceCount;
}
FVector ASimulatedThrowableBase::ComputeBounceVelocity(const FVector& ImpactVelocity, const FVector& HitNormal) const
{
	// -------------------------------------------------------
	// 这里用的是“法向分量 + 切向分量”的分解方式。
	//
	// 目标：
	// 比纯镜面反射更像“重物反弹”。
	//
	// 做法：
	// 1. 速度分解成法向分量和切向分量
	// 2. 法向分量反向并乘反弹系数
	// 3. 切向分量保留但衰减
	// -------------------------------------------------------

	const FVector N = HitNormal.GetSafeNormal();

	// 速度在法线方向上的投影大小
	const float DotVN = FVector::DotProduct(ImpactVelocity, N);

	// 法向分量
	const FVector NormalComp = N * DotVN;

	// 切向分量 = 原速度 - 法向分量
	const FVector TangentComp = ImpactVelocity - NormalComp;

	// 基类默认参数，给一个中性重物感觉
	const float DefaultRestitution = 0.45f;
	const float DefaultTangentDamping = 0.82f;

	// 法向反向，切向衰减
	return (-NormalComp * DefaultRestitution) + (TangentComp * DefaultTangentDamping);
}
FQuat ASimulatedThrowableBase::ComputeTargetLandingQuat(const FVector& SurfaceNormal, const FVector& FinalVelocity) const
{
	// -------------------------------------------------------
	// 基类默认落地姿态规则：
	// - Up 轴对齐地面法线
	// - Forward 尽量取最终速度在地面平面上的投影方向
	//
	// 这样可以得到一个“顺着地面放下去”的结果。
	// -------------------------------------------------------

	const FVector Up = SurfaceNormal.GetSafeNormal();

	FVector Forward = FVector::VectorPlaneProject(FinalVelocity, Up).GetSafeNormal();
	if (Forward.IsNearlyZero())
	{
		Forward = FVector::ForwardVector;
	}

	// Unreal 默认约定：
	// X = Forward
	// Z = Up
	return FRotationMatrix::MakeFromXZ(Forward, Up).ToQuat().GetNormalized();
}
void ASimulatedThrowableBase::UpdatePlayback(float DeltaTime)
{
	// Idle 和 Landed 都不需要更新
	if (State == ESimulatedThrowableState::Idle || State == ESimulatedThrowableState::Landed)
	{
		return;
	}

	// 至少要有两个点才能形成有效轨迹
	if (PathPoints.Num() < 2)
	{
		return;
	}

	// 推进当前播放时间
	PlaybackTime += DeltaTime * PlayRate;

	// -------------------------------------------------------
	// 检查是否跨过了某些反弹时间点
	// 如果跨过，就触发 HandleBounceSpin()
	// -------------------------------------------------------
	while (NextBounceIndex < BounceTimes.Num() && PlaybackTime >= BounceTimes[NextBounceIndex])
	{
		HandleBounceSpin();
		++NextBounceIndex;
	}

	// -------------------------------------------------------
	// 如果还在 Flying，但已经接近终点，则进入 Settling
	// -------------------------------------------------------
	if (State == ESimulatedThrowableState::Flying)
	{
		if ((TotalPathTime - PlaybackTime) <= SettleDuration)
		{
			EnterSettling();
		}
	}

	FVector NewLocation = FVector::ZeroVector;
	FVector NewVelocity = FVector::ZeroVector;

	// 按当前播放时间对轨迹进行采样
	if (!SampleTrajectory(FMath::Min(PlaybackTime, TotalPathTime), NewLocation, NewVelocity))
	{
		return;
	}

	// -------------------------------------------------------
	// Flying 状态：
	// 位置沿轨迹走，旋转走“自由旋转”
	// -------------------------------------------------------
	if (State == ESimulatedThrowableState::Flying)
	{
		// 归一化旋转轴
		const FVector Axis = SpinAxisLocal.GetSafeNormal();

		// 当前帧要增加的旋转角度（弧度）
		const float DeltaRad = FMath::DegreesToRadians(CurrentSpinSpeedDeg * DeltaTime);

		// 构造一个“绕某轴旋转 DeltaRad”的四元数
		const FQuat DeltaQuat(Axis, DeltaRad);

		// 当前自由旋转继续累积
		CurrentFreeSpinQuat = (CurrentFreeSpinQuat * DeltaQuat).GetNormalized();

		// 应用位置 + 自由旋转
		SetActorLocationAndRotation(NewLocation, CurrentFreeSpinQuat);
	}
	// -------------------------------------------------------
	// Settling 状态：
	// 位置继续走轨迹，但旋转从“进入 Settling 时的旋转”
	// 慢慢插值到最终落地目标姿态
	// -------------------------------------------------------
	else if (State == ESimulatedThrowableState::Settling)
	{
		// 防止分母为 0
		const float Denominator = FMath::Max(TotalPathTime - SettleStartTime, KINDA_SMALL_NUMBER);

		// Alpha 表示“收姿态已经进行到什么程度”
		const float Alpha = FMath::Clamp((PlaybackTime - SettleStartTime) / Denominator, 0.f, 1.f);

		// 球面插值（Slerp）比普通线性插值更适合旋转
		const FQuat BlendedQuat = FQuat::Slerp(SettleStartQuat, TargetLandingQuat, Alpha).GetNormalized();

		SetActorLocationAndRotation(NewLocation, BlendedQuat);
	}

	// -------------------------------------------------------
	// 到达终点后，最终锁死
	// -------------------------------------------------------
	if (PlaybackTime >= TotalPathTime)
	{
		FinishLanding();
	}
}

bool ASimulatedThrowableBase::SampleTrajectory(float InTime, FVector& OutLocation, FVector& OutVelocity) const
{
	if (PathPoints.Num() == 0)
	{
		return false;
	}

	// 只有一个点时，直接返回这个点
	if (PathPoints.Num() == 1)
	{
		OutLocation = PathPoints[0].Location;
		OutVelocity = PathPoints[0].Velocity;
		return true;
	}

	// 时间在第一个点之前
	if (InTime <= PathPoints[0].Time)
	{
		OutLocation = PathPoints[0].Location;
		OutVelocity = PathPoints[0].Velocity;
		return true;
	}

	const int32 LastIndex = PathPoints.Num() - 1;

	// 时间在最后一个点之后
	if (InTime >= PathPoints[LastIndex].Time)
	{
		OutLocation = PathPoints[LastIndex].Location;
		OutVelocity = PathPoints[LastIndex].Velocity;
		return true;
	}

	// 在轨迹点数组中找到时间所在的区间 [A, B]
	for (int32 i = 0; i < LastIndex; ++i)
	{
		const FSimulatedTrajectoryPoint& A = PathPoints[i];
		const FSimulatedTrajectoryPoint& B = PathPoints[i + 1];

		if (InTime >= A.Time && InTime <= B.Time)
		{
			// 计算当前时间在这一段里的归一化比例
			const float SegmentDt = FMath::Max(B.Time - A.Time, KINDA_SMALL_NUMBER);
			const float Alpha = FMath::Clamp((InTime - A.Time) / SegmentDt, 0.f, 1.f);

			// 对位置和速度分别做线性插值
			OutLocation = FMath::Lerp(A.Location, B.Location, Alpha);
			OutVelocity = FMath::Lerp(A.Velocity, B.Velocity, Alpha);
			return true;
		}
	}

	return false;
}
void ASimulatedThrowableBase::EnterSettling()
{
	// 只有 Flying 才能切到 Settling
	if (State != ESimulatedThrowableState::Flying)
	{
		return;
	}

	State = ESimulatedThrowableState::Settling;

	// 记录 Settling 开始时间
	SettleStartTime = PlaybackTime;

	// 记录 Settling 开始瞬间的当前旋转
	// 后面会从这个旋转，逐渐插值到 TargetLandingQuat
	SettleStartQuat = GetActorQuat().GetNormalized();

	OnEnterSettling();
}
void ASimulatedThrowableBase::FinishLanding()
{
	State = ESimulatedThrowableState::Landed;

	// 最终播放时间直接钉到总时长
	PlaybackTime = TotalPathTime;

	// 停止自由旋转
	CurrentSpinSpeedDeg = 0.f;

	// 位置和旋转最终强制锁死
	SetActorLocationAndRotation(FinalLandingLocation, TargetLandingQuat);

	OnLanded();
}

void ASimulatedThrowableBase::HandleBounceSpin()
{
	// 基类默认视觉规则：
	// 碰撞后旋转方向反过来，同时转速衰减
	CurrentSpinSpeedDeg = -CurrentSpinSpeedDeg * SpinBounceDamping;
}
void ASimulatedThrowableBase::OnEnterSettling()
{
	// 基类默认留空，交给子类扩展
}

void ASimulatedThrowableBase::OnLanded()
{
	// 基类默认留空，交给子类扩展
}

void ASimulatedThrowableBase::DebugDrawTrajectory() const
{
	UWorld* World = GetWorld();
	if (!World || PathPoints.Num() < 2)
	{
		return;
	}

	// 画轨迹折线
	for (int32 i = 0; i < PathPoints.Num() - 1; ++i)
	{
		// 如果下一点是反弹点，就画成黄色，否则绿色
		const FColor Color = PathPoints[i + 1].bBouncePoint ? FColor::Yellow : FColor::Green;

		DrawDebugLine(
			World,
			PathPoints[i].Location,
			PathPoints[i + 1].Location,
			Color,
			false,
			4.f,
			0,
			2.f
		);
	}

	// 最终落地点画个红球
	DrawDebugSphere(
		World,
		FinalLandingLocation,
		12.f,
		12,
		FColor::Red,
		false,
		4.f
	);
}
// Called when the game starts or when spawned


// Called every frame

