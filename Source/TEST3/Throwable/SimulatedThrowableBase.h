// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SimulatedThrowableBase.generated.h"
/**
 * 单个轨迹点。
 *
 * 这套系统不是让投掷物真的开启刚体模拟飞行，
 * 而是先离线求解出一串轨迹点，再按时间进行播放。
 *
 * 每个点里记录：
 * - Location：该时刻的位置
 * - Velocity：该时刻的速度
 * - Time：从发射开始累计到这个点的时间
 * - bBouncePoint：这个点是不是“反弹点”
 */
USTRUCT(BlueprintType)
struct FSimulatedTrajectoryPoint
{
	GENERATED_BODY()

	/** 该轨迹点在世界空间的位置 */
	UPROPERTY()
	FVector Location = FVector::ZeroVector;

	/** 该轨迹点对应的速度 */
	UPROPERTY()
	FVector Velocity = FVector::ZeroVector;

	/** 从发射开始累计到这个点的时间 */
	UPROPERTY()
	float Time = 0.f;

	/** 这个点是否是一次真实碰撞/反弹点 */
	UPROPERTY()
	bool bBouncePoint = false;

	FSimulatedTrajectoryPoint() {}

	FSimulatedTrajectoryPoint(
		const FVector& InLocation,
		const FVector& InVelocity,
		float InTime,
		bool bInBouncePoint)
		: Location(InLocation)
		, Velocity(InVelocity)
		, Time(InTime)
		, bBouncePoint(bInBouncePoint)
	{
	}
};
/**
 * 投掷物运行状态。
 *
 * Idle     ：空闲，尚未发射
 * Flying   ：正常沿轨迹飞行中
 * Settling ：接近终点，正在“收姿态”
 * Landed   ：已经落地并锁死
 */
UENUM(BlueprintType)
enum class ESimulatedThrowableState : uint8
{
	Idle,
	Flying,
	Settling,
	Landed
};
/**
 * 模拟投掷物基类。
 *
 * 这个类是整个系统的核心。
 * 它负责：
 *
 * 1. 伪物理轨迹求解
 *    - 重力
 *    - 撞墙
 *    - 反弹
 *    - 最终落地
 *
 * 2. 按轨迹播放位置
 *    - 不依赖真实刚体模拟
 *    - 根据轨迹点进行插值
 *
 * 3. 视觉旋转
 *    - 飞行中自由旋转
 *    - 反弹后改变旋转方向/速度
 *
 * 4. 末端收姿态
 *    - 快到终点时，从自由旋转逐渐插值到目标姿态
 *
 * 5. 最终锁死
 *    - 到终点瞬间，把位置和旋转强制锁到预期结果
 *
 * 子类需要重写的主要内容：
 * - CanBounceOnSurface()：能不能反弹
 * - ComputeBounceVelocity()：怎么反弹
 * - ComputeTargetLandingQuat()：最终姿态怎么算
 * - HandleBounceSpin()：反弹时旋转如何变化
 * - OnLanded()：落地后做什么
 */
UCLASS()
class TEST3_API ASimulatedThrowableBase : public AActor
{
	GENERATED_BODY()
public:
	ASimulatedThrowableBase();

	virtual void Tick(float DeltaTime) override;

	/**
	 * 外部统一发射入口。
	 *
	 * 调用后会：
	 * 1. 重置当前状态
	 * 2. 求解整条伪物理轨迹
	 * 3. 进入 Flying 状态
	 *
	 * @param StartLocation 发射起点
	 * @param InitialVelocity 初速度
	 */
	UFUNCTION(BlueprintCallable, Category = "Throwable")
	virtual void LaunchThrowable(const FVector& StartLocation, const FVector& InitialVelocity);
protected:
	virtual void BeginPlay() override;
		protected:
	// =========================================================
	// 轨迹求解阶段
	// =========================================================

	/**
	 * 求解完整轨迹。
	 *
	 * 这一步是“离线求解”：
	 * 不是边飞边算，而是在真正播放前，把整条轨迹先算好。
	 *
	 * @return 成功则返回 true，失败返回 false
	 */
	virtual bool SolveTrajectory(const FVector& StartLocation, const FVector& InitialVelocity);

	/**
	 * 当前表面是否允许反弹。
	 *
	 * 子类可以用它控制：
	 * - 瓶子：只在墙面反弹
	 * - 手雷：墙面和地面都能弹
	 * - 飞刀：基本不弹，直接插住
	 */
	virtual bool CanBounceOnSurface(const FHitResult& Hit, const FVector& ImpactVelocity, int32 CurrentBounceCount) const;

	/**
	 * 计算反弹后的新速度。
	 *
	 * 子类可以通过重写这个函数，定义不同投掷物的弹性和“笨重感”。
	 */
	virtual FVector ComputeBounceVelocity(const FVector& ImpactVelocity, const FVector& HitNormal) const;

	/**
	 * 计算最终落地目标姿态。
	 *
	 * 例如：
	 * - 瓶子：必须立住
	 * - 手雷：可以贴着地面躺
	 * - 飞刀：刀尖插进命中表面
	 */
	virtual FQuat ComputeTargetLandingQuat(const FVector& SurfaceNormal, const FVector& FinalVelocity) const;

	// =========================================================
	// 播放阶段
	// =========================================================

	/**
	 * 每帧推进播放。
	 *
	 * 它会根据当前状态：
	 * - Flying：位置按轨迹走，旋转按自由旋转走
	 * - Settling：位置继续按轨迹走，旋转插值到目标姿态
	 * - Landed：停止
	 */
	virtual void UpdatePlayback(float DeltaTime);

	/**
	 * 按时间对轨迹进行采样。
	 *
	 * 输入一个播放时间，输出这一时刻对应的位置和速度。
	 * 内部是通过在相邻轨迹点之间做插值得到结果。
	 */
	virtual bool SampleTrajectory(float InTime, FVector& OutLocation, FVector& OutVelocity) const;

	/**
	 * 进入 Settling 状态。
	 *
	 * Settling 的作用：
	 * 在快到终点时，不再完全依赖“自由旋转”，
	 * 而是慢慢向目标落地姿态过渡。
	 */
	virtual void EnterSettling();

	/**
	 * 最终落地收尾。
	 *
	 * 这一步会把位置和旋转强制锁死到最终结果，
	 * 防止因为浮点误差或插值误差，出现“差一点没站正”的情况。
	 */
	virtual void FinishLanding();

	// =========================================================
	// 事件钩子（给子类覆写）
	// =========================================================

	/**
	 * 当播放时间跨过某次反弹点时触发。
	 *
	 * 这个函数不改位置，只改“视觉旋转”的规则。
	 * 例如：
	 * - 反向旋转
	 * - 降低转速
	 * - 停止旋转
	 */
	virtual void HandleBounceSpin();

	/**
	 * 刚进入 Settling 阶段时触发。
	 * 子类可以在这里做音效、特效、状态切换等。
	 */
	virtual void OnEnterSettling();

	/**
	 * 完全落地后触发。
	 * 子类可以在这里做：
	 * - 爆炸
	 * - 碎裂
	 * - 开始倒计时
	 * - 维持静止
	 */
	virtual void OnLanded();

	// =========================================================
	// 调试
	// =========================================================

	/** 画出轨迹调试线 */
	virtual void DebugDrawTrajectory() const;

protected:
	/** 根组件 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Throwable")
	TObjectPtr<USceneComponent> SceneRoot;

	/**
	 * 可视网格。
	 *
	 * 注意：
	 * 这里默认不使用真实物理模拟，不开 SimulatePhysics。
	 * 位置和旋转都由代码手动驱动。
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Throwable")
	TObjectPtr<UStaticMeshComponent> VisualMesh;

	// =========================
	// 轨迹求解参数
	// =========================

	/** 重力加速度 Z 分量，默认接近 UE 世界重力 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Throwable|Solve")
	float GravityZ = -980.f;

	/**
	 * 单步模拟时间。
	 *
	 * 越小越精确，但轨迹点越多，性能消耗也越高。
	 * 通常 0.01 ~ 0.03 是比较常见的取值。
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Throwable|Solve")
	float SimStep = 0.02f;

	/** 最大模拟时长，用于防止极端情况下死循环 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Throwable|Solve")
	float MaxSimTime = 4.0f;

	/** 最大反弹次数 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Throwable|Solve")
	int32 MaxBounceCount = 2;

	/**
	 * 扫描球半径。
	 *
	 * 我们不是用点线检测，而是用球扫（Sweep）。
	 * 这样能更接近“有体积的物体”。
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Throwable|Solve")
	float TraceRadius = 4.f;

	/** 扫描碰撞通道 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Throwable|Solve")
	TEnumAsByte<ECollisionChannel> TraceChannel = ECC_WorldStatic;

	/**
	 * 法线 Z 大于这个值时，认为撞到的是“地面”。
	 *
	 * 例如：
	 * - 墙面：法线 Z 通常接近 0
	 * - 地面：法线 Z 接近 1
	 * - 斜坡：处于中间
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Throwable|Solve")
	float FloorNormalZ = 0.70f;

	/**
	 * 速度低于这个值时，即使命中的是地面，也认为它该停了。
	 * 这样可以避免小幅度无意义抖动。
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Throwable|Solve")
	float StopSpeedThreshold = 120.f;

	/**
	 * 每次命中后，沿法线往外推一点。
	 *
	 * 作用：
	 * 防止下一帧仍然从墙里面开始，导致立刻重复命中同一面。
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Throwable|Solve")
	float SurfacePushOut = 2.f;

	/** 是否绘制轨迹调试线 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Throwable|Debug")
	bool bDrawDebug = true;

	// =========================
	// 播放参数
	// =========================

	/** 轨迹整体播放速率 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Throwable|Play")
	float PlayRate = 1.f;

	/**
	 * 距终点最后多少秒开始收姿态。
	 *
	 * 比如值为 0.25：
	 * 那么轨迹总时长如果是 1.2 秒，
	 * 则在 0.95 秒时进入 Settling。
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Throwable|Play")
	float SettleDuration = 0.22f;

	/**
	 * 落地高度偏移。
	 *
	 * 如果模型 Pivot 在中心位置，
	 * 那么为了让物体最终“站在地面上”，通常需要加这个偏移。
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Throwable|Play")
	float LandingHeightOffset = 0.f;

	// =========================
	// 视觉旋转参数
	// =========================

	/**
	 * 飞行中绕哪根本地轴旋转。
	 *
	 * 例如瓶子可能想绕本地 Y 轴翻滚。
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Throwable|Spin")
	FVector SpinAxisLocal = FVector(0.f, 1.f, 0.f);

	/** 初始视觉转速（度/秒） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Throwable|Spin")
	float InitialSpinSpeedDeg = 720.f;

	/** 反弹后旋转速度的衰减系数 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Throwable|Spin")
	float SpinBounceDamping = 0.75f;

protected:
	/** 已求解好的轨迹点数组 */
	UPROPERTY()
	TArray<FSimulatedTrajectoryPoint> PathPoints;

	/**
	 * 每次真实反弹发生的时间点。
	 *
	 * 播放阶段会根据 PlaybackTime 是否跨过这些时间点，
	 * 决定是否触发 HandleBounceSpin()。
	 */
	UPROPERTY()
	TArray<float> BounceTimes;

	/** 当前状态 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Throwable")
	ESimulatedThrowableState State = ESimulatedThrowableState::Idle;

	/** 当前已经播放到轨迹的哪个时间 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Throwable")
	float PlaybackTime = 0.f;

	/** 整条轨迹总时长 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Throwable")
	float TotalPathTime = 0.f;

	/** 下一个待处理的反弹时间点索引 */
	UPROPERTY()
	int32 NextBounceIndex = 0;

	/** 最终落地点 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Throwable")
	FVector FinalLandingLocation = FVector::ZeroVector;

	/** 最终落地表面法线 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Throwable")
	FVector FinalHitNormal = FVector::UpVector;

	/** 落地前最后一段速度 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Throwable")
	FVector FinalVelocityBeforeLanding = FVector::ZeroVector;

	/** 最终落地目标旋转 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Throwable")
	FQuat TargetLandingQuat = FQuat::Identity;

	/** Flying 状态下使用的自由旋转 */
	UPROPERTY()
	FQuat CurrentFreeSpinQuat = FQuat::Identity;

	/** 当前自由旋转速度 */
	UPROPERTY()
	float CurrentSpinSpeedDeg = 0.f;

	/** Settling 开始时间 */
	UPROPERTY()
	float SettleStartTime = 0.f;

	/** 刚进入 Settling 时的旋转 */
	UPROPERTY()
	FQuat SettleStartQuat = FQuat::Identity;
};
