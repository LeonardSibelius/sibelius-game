#include "CrownArena.h"
#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

namespace CrownSet
{
	constexpr double Tau=2.*UE_PI;
	FVector Rad(double T,double R,double H) { return FVector(R*FMath::Cos(T),R*FMath::Sin(T),H); }
	FQuat Turn(double T) { return FQuat(FVector::UpVector,T); }

	enum ELook { Night, Obsidian, Steel, Brass, Wine, Gold, Warm, White, Cyan, Indigo, Scarlet, Races, Flash, Seats, Denim, Aubergine, Bronze, Total };
	enum EForm { Cube, Drum, Ball };
	struct FBatch
	{
		UInstancedStaticMeshComponent* Component=nullptr;
		TArray<FTransform> Parts;
	};
	// All dimensions in cm. Geometry is batched by material and shape. Only the
	// approach and door surround have collision, leaving the paired moves clear.
	struct FSet
	{
		ACrownVenue* Owner;
		FBatch Batches[Total*3];
		UMaterialInterface* Looks[Total]={};
		UStaticMesh* Forms[3]={};
		FSet(ACrownVenue* In) : Owner(In)
		{
			Forms[Cube]=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"));
			Forms[Drum]=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
			Forms[Ball]=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Sphere.Sphere"));
			auto* Neon=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Genesis/M_GenesisGlow.M_GenesisGlow"));
			auto Dye=[&](ELook Key, FLinearColor Tint,float Power=1.f)
			{
				if (auto* MID=UMaterialInstanceDynamic::Create(Neon,Owner))
				{
					MID->SetVectorParameterValue(TEXT("Color"),Tint);
					MID->SetScalarParameterValue(TEXT("Intensity"),Power);
					Looks[Key]=MID;
				}
			};
			Dye(Night,{.005f,.008f,.026f});
			Dye(Obsidian,{.014f,.021f,.06f});
			Dye(Steel,{.066f,.102f,.18f});
			Dye(Wine,{.09f,.004f,.024f});
			Dye(Gold,{1.f,.37f,.052f},3.1f);
			Dye(Warm,{1.f,.63f,.24f},9.f);
			Dye(White,{.84f,.9f,1.f},14.f);
			Dye(Cyan,{.025f,.55f,1.f},3.2f);
			Dye(Indigo,{.18f,.055f,1.f},2.8f);
			Dye(Scarlet,{1.f,.013f,.071f},3.85f);
			Dye(Seats,{.009f,.013f,.025f});
			Dye(Denim,{.013f,.023f,.065f});
			Dye(Aubergine,{.045f,.009f,.032f});
			Dye(Bronze,{.071f,.033f,.024f});
			Looks[Brass]=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Maps/Eclipse/M_Gold.M_Gold"));
			Looks[Races]=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Maps/Crown/M_Ribbons.M_Ribbons"));
			Looks[Flash]=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Maps/Crown/M_Tribune.M_Tribune"));
		}
		void Put(EForm Form, ELook Look, FVector P, FVector Dimensions, FQuat Q=FQuat::Identity)
		{
			auto& B=Batches[Form*Total+Look];
			if (!B.Component)
			{
				auto* C=NewObject<UInstancedStaticMeshComponent>(Owner);
				C->SetupAttachment(Owner->GetRootComponent());
				C->SetMobility(EComponentMobility::Movable);
				C->SetStaticMesh(Forms[Form]);
				C->SetMaterial(0,Looks[Look]);
				C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				C->SetCanEverAffectNavigation(false);
				C->SetCastShadow(false);
				C->SetVisibleInRayTracing(false);
				C->SetAffectDistanceFieldLighting(false);
				C->SetAffectDynamicIndirectLighting(false);
				C->RegisterComponent();
				B.Component=C;
			}
			B.Parts.Emplace(Q,P,Dimensions*.01);
		}
		void Done()
		{
			int32 Count=0,N=0;
			for (FBatch& B:Batches) if (B.Component)
			{
				B.Component->AddInstances(B.Parts,false,false,false);
				Count+=B.Parts.Num();
				++N;
			}
			UE_LOG(LogTemp,Display,TEXT("Arena: %d scenic pieces in %d batches"),Count,N);
		}
		void Box(ELook M,FVector At,FVector Size,FQuat Q=FQuat::Identity) { Put(Cube,M,At,Size,Q); }
		void Orb(ELook M,FVector At,double D) { Put(Ball,M,At,FVector(D)); }
		void Bar(ELook M,FVector A,FVector B,double D)
		{
			Put(Cube,M,(A+B)*.5,FVector((B-A).Size()+.5,D,D),(B-A).Rotation().Quaternion());
		}
		void Band(ELook M,FVector Center,double R,double Width,double H,int32 Count=96)
		{
			for(int32 I=0; I<Count; ++I)
			{
				const double T=I*Tau/Count;
				Box(M,Center+Rad(T,R,0),FVector(Width,2.*(R+Width*.5)*FMath::Tan(UE_PI/Count)+.4,H),Turn(T));
			}
		}
		void Solid(FVector At,FVector Size, const TCHAR* Finish, double Pitch=0,EForm Shape=Cube)
		{
			auto* C=NewObject<UStaticMeshComponent>(Owner);
			C->SetupAttachment(Owner->GetRootComponent());
			C->SetMobility(EComponentMobility::Movable);
			C->SetStaticMesh(Forms[Shape]);
			C->SetMaterial(0,LoadObject<UMaterialInterface>(nullptr,*FString::Printf(TEXT("/Game/Maps/Eclipse/M_%s.M_%s"),Finish,Finish)));
			C->SetRelativeTransform(FTransform(FRotator(Pitch,0,0),At,Size*.01));
			C->SetCollisionProfileName(TEXT("BlockAll"));
			C->SetCanEverAffectNavigation(false);
			C->RegisterComponent();
		}
		void Lamp(FVector P, FLinearColor Tint, float Cd, float Range)
		{
			auto* L=NewObject<UPointLightComponent>(Owner);
			L->SetupAttachment(Owner->GetRootComponent());
			L->SetMobility(EComponentMobility::Movable);
			L->SetRelativeLocation(P);
			L->SetCastShadows(false);
			L->SetLightColor(Tint);
			L->SetIntensityUnits(ELightUnits::Candelas);
			L->SetIntensity(Cd);
			L->SetAttenuationRadius(Range);
			L->SetSourceRadius(26);
			L->SetVolumetricScatteringIntensity(.14f);
			L->RegisterComponent();
		}
		void Words(FVector At, double Yaw,const TCHAR* Message,float Em)
		{
			auto* C=NewObject<UTextRenderComponent>(Owner);
			C->SetupAttachment(Owner->GetRootComponent());
			C->SetRelativeLocationAndRotation(At,FRotator(0,Yaw,0));
			C->SetText(FText::FromString(Message));
			C->SetHorizontalAlignment(EHTA_Center);
			C->SetVerticalAlignment(EVRTA_TextCenter);
			C->SetWorldSize(Em);
			C->SetTextRenderColor(FColor(255,223,158));
			C->SetCastShadow(false);
			C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			C->RegisterComponent();
		}
		// Seven luminous peaks and a diamond set inside a circular medallion.
		void Crest(FVector Center, double T, double Scale)
		{
			auto P=[&](double Y, double Z) { return Center+Turn(T).RotateVector(FVector(0,Y*Scale,Z*Scale)); };
			for(int32 I=0; I<64; ++I)
			{
				const double A=I*Tau/64,B=(I+1)*Tau/64;
				Bar(I%8==0?Warm:Gold,P(139*FMath::Cos(A),139*FMath::Sin(A)),P(139*FMath::Cos(B),139*FMath::Sin(B)),3.2*Scale);
			}
			for(int S:{-1,1})
			{
				const FVector Chain[]={P(0,81),P(34*S,17),P(63*S,57),P(64*S,3),P(102*S,32),P(76*S,-40),P(0,-40)};
				for(int I=0;I<6; I++) Bar(Warm,Chain[I],Chain[I+1],7*Scale);
				Bar(Gold,P(0,-57),P(73*S,-57),6*Scale);
				Orb(Gold,P(104*S,37),11*Scale);
			}
			Box(Gold,P(0,3),FVector(6.,26.,26.)*Scale,Turn(T)*FRotator(0,0,45).Quaternion());
		}
	};
}

void ACrownVenue::BuildEntrance()
{
	using namespace CrownSet;
	FSet S(this);
	// Local X leads in from the road, -Y continues toward the house.
	const FVector Hub(4350,0,0);
	const FLinearColor Honey(1.f,.42f,.12f);
	S.Solid({950,0,-108},{1516,1050,46},TEXT("Ink"),6.47);
	S.Solid({1980,0,-202},{568,1270,404},TEXT("Ink"));

	S.Solid({2127,0,215},{26,1160,430},TEXT("Iron"));
	S.Solid({4350,0,122},{4270,4270,1440},TEXT("Iron"),0,Drum);
	S.Put(Drum,Night,Hub+FVector(0,0,129),{4320,4320,1330});
	S.Put(Drum,Obsidian,Hub+FVector(0,0,827),{4500,4500,245});
	S.Put(Ball,Steel,Hub+FVector(0,0,906),{4400,4400,1130});
	for (int32 I=0; I<96; ++I)
	{
		const double A=I*Tau/96;
		const int J=FMath::Abs(I-48);
		const FQuat Q=Turn(A);
		auto Wall=[&](ELook M,double R,double Z,double D,double W,double H)
		{ S.Box(M,Hub+Rad(A,R,Z),{D,W,H},Q); };
		if (J>4)
		{
			Wall(Obsidian,2160,230,18,136,916);
			Wall(I%2 ? Steel : Bronze,2178,344,12,97,548);
			Wall(Night,2189,343,12,86,539);
			for(int K=-2;K<=2;++K) S.Box(K==0 ? Warm : Gold,Hub+Rad(A,2202,351)+Q.RotateVector({0.,K*16.,0.}),{6.,2.8,469.},Q);
			Wall(Brass,2210,205,72,16,945);
		}
		Wall(I%4==0?Brass:Night,2250,798,38,147,195);
		Wall(I%3?Indigo:Gold,2272,801,8,4,148);
		const double CrestH=1036+346*FMath::Pow(.5+.5*FMath::Cos(A*12),3.);
		Wall(Brass,2190,(CrestH+960)/2,30,22,CrestH-960);
		Wall(Gold,2211,(CrestH+960)/2,9,5,CrestH-957);
		S.Orb(Warm,Hub+Rad(A,2190,CrestH+5),13.);
		if (I%3==0)
		{
			for(int K=0;K<12;++K)
			{
				auto Rib=[&](int L){return Hub+Rad(A,2208*FMath::Cos(L*Tau/48),912+570*FMath::Sin(L*Tau/48));};
				S.Bar(I%6?Bronze:Gold,Rib(K),Rib(K+1),6.);
			}
		}
	}
	for (double Z:{661.,696.,906.,951.}) S.Band(Z==696?Indigo:Gold,Hub+FVector(0,0,Z),2291,28,13);
	for(int Side:{-1,1})
	{
		S.Solid({2190.,Side*789.,149.},{252,501,760},TEXT("Iron"));
		S.Box(Obsidian,{2111.,Side*123.,164.},{30,238,328});
		for(double Y:{13.,232.}) S.Box(Brass,{2090.,Side*Y,164.},{14,10,328});
		S.Box(Warm,{2075.,Side*43.,154.},{13,8,85});
		for (int I=0; I<6; ++I)
		{
			const double Y=Side*(280.+48.*I);
			S.Box(Brass,{2070,Y,179},{67,44,358});
			S.Box(I%2?Gold:Warm,{2028,Y,179},{8,5,331});
		}
		for (int I=0;I<6;++I)
		{
			const double Y=Side*(639.+72.*I);
			const double H=1096-I*89;
			S.Box(Night,{1960,Y,H*.5-113},{247,69,H+226});
			S.Box(Brass,{1826,Y,H*.5},{14,53,H});
			S.Box(I%2?Warm:Gold,{1810,Y,H*.5},{14,10,H});
			S.Box(Side<0 ? Cyan:Scarlet,{1805,Y,196},{24,24,361});
		}
		S.Lamp({1650.,Side*730.,396.},Side<0?FLinearColor(.03f,.42f,1.f):FLinearColor(1,.02f,.11f),519,861);
		S.Lamp({1835.,Side*264.,301.},Honey,214,572);
		for(double Y:{236.,469.})
		{
			S.Bar(Y==236?Gold:Warm,{218.,Side*Y,-166.},{1700.,Side*Y,3.},5);
			S.Box(Gold,{1916.,Side*Y,2.},{442,6,4});
		}
		for(int I=0; I<8;++I)
		{
			const double X=392.+214*I,Y=Side*471.,Z=FMath::Min(0.,(X-1700.)*.1133);
			S.Put(Drum,Brass,{X,Y,Z+42},{28,28,93});
			S.Put(Drum,Side<0?Cyan:Scarlet,{X,Y,Z+82},{29,29,20});
			S.Orb(Warm,{X,Y,Z+102},23);
			if (I%3==0) S.Lamp({X,Y,Z+111},Honey,73,389);
			if (I>0)
			{
				for(int K=0;K<6;++K)
				{
					auto Cord=[&](int N){const double T=N/6.;return FVector(X-214+214*T,Y,Z+55.+23*T-25*FMath::Sin(T*UE_PI));};
					S.Bar(Wine,Cord(K),Cord(K+1),8);
				}
			}
		}
	}
	S.Box(Night,{1950,0,514},{440,1220,350});
	S.Box(Obsidian,{1815,0,497},{214,1230,266});
	for (double H:{346.,365.,633.,652.}) S.Box(H==365||H==633?Gold:Brass,{1689,0,H},{43,1245,11});
	S.Words({1688,0,544},180,TEXT("C R O W N"),138.f);
	S.Words({1688,0,421},180,TEXT("W R E S T L I N G    /    A R E N A"),43.f);
	S.Lamp({1377,0,478},Honey,516,695);
	for(int I=-9;I<=9;++I) S.Orb(Warm,{1740.,I*59.,329.},12);
	S.Put(Drum,Night,{1876,0,924},{594,594,192},FRotator(-90,0,0).Quaternion());
	S.Crest({1754,0,923},0,1.84);
	for(int I=0;I<96;++I)
	{
		double A=Tau*I/96;
		S.Bar(Gold,{1760,278*FMath::Cos(A),923+278*FMath::Sin(A)},{1760,(I%2?291.:323.)*FMath::Cos(A),923+(I%2?291.:323.)*FMath::Sin(A)},3.5);
	}
	S.Done();
	auto* Trigger=NewObject<UBoxComponent>(this);
	Trigger->SetupAttachment(RootComponent);
	Trigger->SetBoxExtent(FVector(38,246,154));
	Trigger->SetRelativeLocation({2084,0,149});
	Trigger->SetCollisionProfileName(TEXT("NoCollision"));
	Trigger->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Trigger->SetCollisionResponseToAllChannels(ECR_Ignore);
	Trigger->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
	Trigger->RegisterComponent();
}


void ACrownVenue::BuildStadium()
{
	using namespace CrownSet;
	FSet S(this);
	FRandomStream Random(14849);
	const FVector O=FVector::ZeroVector;
	for(double R:{875.,884.,1144.,1155.}) S.Band(R<900?Gold:Indigo,O+FVector(0,0,1),R,4,2);
	S.Band(Night,{0,0,32},1245,33,127);
	S.Band(Races,{0,0,56},1226,8,56);
	S.Band(Gold,{0,0,92},1225,10,4);
	S.Band(Indigo,{0,0,14},1225,10,5);
	// The seating bowl is broken up by twenty illuminated staircases.
	for(int Row=0;Row<12;++Row)
	{
		const double R=1344+Row*98, Z=Row*41.;
		S.Band(Row%2?Obsidian:Night,{0,0,Z-41},R,101,85,128);
		const int32 N=FMath::RoundToInt(Tau*R/20./53.);
		for(int Bay=0;Bay<20;++Bay)
		{
			const double Base=(Bay+.5)*Tau/20.;
			S.Box(Row%4==0?Warm:Gold,Rad(Base,R-50,Z-6),{5,67,5},Turn(Base));
			for(int I=1;I<N;I++)
			{
				if(Random.FRand()<.065f) continue;
				const double T=Base+(I+.12*Random.FRandRange(-1.f,1.f))*Tau/(20.*N);
				const double H=Z+Random.FRandRange(68.f,101.f);
				const int32 V=Random.RandRange(0,9);
				const ELook Shirt=V<4?Seats:V<7?Denim:V<9?Aubergine:Denim;
				S.Put(Ball,Shirt,Rad(T,R,H-43),{31,47,76},Turn(T));
				S.Put(Ball,V%3?Bronze:Denim,Rad(T,R-3,H),{22,21,29});
				if(Random.FRand()<.13f)
				{
					const FVector Hand=Rad(T+.015,R-22,H+31);
					S.Bar(Shirt,Rad(T,R,H-23),Hand,10);
					S.Orb(Flash,Hand,16);
				}
				else if (V==1) S.Orb(Flash,Rad(T,R-19,H-11),14);
			}
		}
	}
	S.Band(Night,{0,0,344},2540,74,882,128);
	S.Band(Races,{0,0,704},2496,17,104,128);
	for(double H:{630.,779.,797.}) S.Band(H==797?Warm:Gold,{0,0,H},2480,33,6,128);
	// Paired illuminated wings and radial floodlight banks above the audience.
	for(int K=0;K<16;K++)
	{
		const double T=K*Tau/16.;
		const ELook Side=FMath::Sin(T)<0?Cyan:Scarlet;
		for(int J=-7;J<=7;J++)
		{
			const double A=T+J*Tau/240.,H=1000.+267.*FMath::Square(1.-FMath::Abs(J)/8.);
			S.Box(Obsidian,Rad(A,2514,(H+790)*.5),{64,65,H-790},Turn(A));
			S.Box(J%3?Side:Gold,Rad(A,2470,(H+817)*.5),{12,8,H-817},Turn(A));
			S.Box(Warm,Rad(A,2470,H),{26,65,8},Turn(A));
		}
		if(K%4==0)
		{
			S.Put(Drum,Night,Rad(T,2406,1034),{580,580,48},Turn(T)*FRotator(90,0,0).Quaternion());
			S.Crest(Rad(T,2364,1034),T,1.95);
		}
		else
		{
			S.Bar(Steel,Rad(T,2515,809),Rad(T,1846,1035),34);
			S.Box(Night,Rad(T,1846,1035),{77,342,104},Turn(T));
			for(int I=-3;I<=3;++I)
				for(double Z:{1008.,1058.}) S.Orb(I%2?White:Warm,Rad(T+.024*I,1805,Z),33);
		}
	}
	S.Band(Indigo,{0,0,1123},1870,22,8,128);
	S.Band(Gold,{0,0,1136},1870,22,6,128);
	S.Done();
}
