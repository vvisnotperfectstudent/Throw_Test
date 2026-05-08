#include "ThrowableLauncherComponent.h"

#include "ThrowableFactory.h"
#include "SimulatedThrowableBase.h"

#include "GameFramework/Character.h"
#include "GameFramework/Controller.h"
#include "Components/SkeletalMeshComponent.h"
#include "DrawDebugHelpers.h"

UThrowableLauncherComponent::UThrowableLauncherComponent()
{
	// 发射组件本身不需要 Tick
	PrimaryComponentTick.bCanEverTick = false;
}

void UThrowableLauncherComponent::BeginPlay()
{
	Super::BeginPlay();
}

void UThrowableLauncherComponent::SetCurrentThrowableType(EThrowableType NewType)
{
	CurrentThrowableType = NewType;
}

ASimulatedThrowableBase* UThrowableLauncherComponent::ThrowCurrentThrowable()
{
	// 直接转发到“按指定类型投掷”
	return ThrowThrowableByType(CurrentThrowableType);
}

ASimulatedThrowableBase* UThrowableLauncherComponent::ThrowThrowableByType(EThrowableType InType)
{
	// 没注册表就查不到配置
	if (!Registry)
	{
		return nullptr;
	}

	const FThrowableDefinition* Definition = Registry->FindDefinition(InType);
	if (!Definition)
	{
		return nullptr;
	}

	FTransform SpawnTransform;
	FVector InitialVelocity = FVector::ZeroVector;

	// 根据配置构造发射点和初速度
	if (!BuildThrowParams(*Definition, SpawnTransform, InitialVelocity))
	{
		return nullptr;
	}

	AActor* OwnerActor = GetOwner();
	APawn* OwnerPawn = Cast<APawn>(OwnerActor);

	// 调用工厂生成对应投掷物实例
	ASimulatedThrowableBase* Throwable = UThrowableFactory::SpawnThrowableByDefinition(
		this,
		*Definition,
		SpawnTransform,
		OwnerActor,
		OwnerPawn
	);

	if (!Throwable)
	{
		return nullptr;
	}

	// 生成成功后，正式发射
	Throwable->LaunchThrowable(
		SpawnTransform.GetLocation(),
		InitialVelocity
	);

	// 画一个简单的方向箭头，帮助调试发射方向是否正确
	if (bDebugThrow)
	{
		DrawDebugDirectionalArrow(
			GetWorld(),
			SpawnTransform.GetLocation(),
			SpawnTransform.GetLocation() + InitialVelocity.GetSafeNormal() * 120.f,
			30.f,
			FColor::Cyan,
			false,
			2.f,
			0,
			2.f
		);
	}

	return Throwable;
}

bool UThrowableLauncherComponent::BuildThrowParams(
	const FThrowableDefinition& Definition,
	FTransform& OutSpawnTransform,
	FVector& OutInitialVelocity
) const
{
	AActor* OwnerActor = GetOwner();
	if (!OwnerActor)
	{
		return false;
	}

	ACharacter* CharacterOwner = Cast<ACharacter>(OwnerActor);

	// -------------------------------------------------------
	// 1. 确定投掷朝向
	// -------------------------------------------------------

	// 默认先使用角色自身朝向
	FRotator AimRotation = OwnerActor->GetActorRotation();

	// 如果配置要求使用 ControlRotation，并且拥有 Controller，
	// 那就用控制器朝向（通常更接近镜头/准星方向）
	if (Definition.bUseControlRotation && CharacterOwner && CharacterOwner->Controller)
	{
		AimRotation = CharacterOwner->Controller->GetControlRotation();
	}

	// -------------------------------------------------------
	// 2. 确定发射起点
	// -------------------------------------------------------

	// 默认起点：角色位置
	FVector SpawnLocation = OwnerActor->GetActorLocation();

	// 优先使用配置中的 Socket，否则用默认 Socket
	const FName SocketToUse = Definition.SpawnSocketName.IsNone()
		? DefaultSpawnSocketName
		: Definition.SpawnSocketName;

	// 如果角色有 Mesh，并且 Mesh 上存在这个 Socket，就用 Socket 位置
	if (CharacterOwner &&
		CharacterOwner->GetMesh() &&
		!SocketToUse.IsNone() &&
		CharacterOwner->GetMesh()->DoesSocketExist(SocketToUse))
	{
		SpawnLocation = CharacterOwner->GetMesh()->GetSocketLocation(SocketToUse);
	}

	// 在 Socket 基础上做前向和上向偏移
	SpawnLocation += AimRotation.Vector() * Definition.ForwardOffset;
	SpawnLocation += FVector(0.f, 0.f, Definition.UpOffset);

	// 输出生成 Transform
	OutSpawnTransform = FTransform(AimRotation, SpawnLocation);

	// -------------------------------------------------------
	// 3. 计算初速度
	// -------------------------------------------------------
	OutInitialVelocity =
		AimRotation.Vector() * Definition.LaunchSpeed +
		FVector(0.f, 0.f, Definition.VerticalBoost);

	return true;
}