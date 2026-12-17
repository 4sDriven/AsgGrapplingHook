#include "Equipment/GrappleViewmodelMotion.h"

namespace
{
	struct FGrappleMotionKey
	{
		float Phase;
		float Forward;
		float Right;
		float Up;
		float Pitch;
		float Yaw;
		float Roll;
	};

static const FGrappleMotionKey GRunFwdKeys[] =
{
	{ 0.0000f, 0.1790f, -0.1719f, -0.4373f, -1.0114f, 1.6082f, 0.1321f },
	{ 0.0455f, 0.3209f, -0.5376f, -0.2125f, -1.1683f, 1.6294f, -0.0929f },
	{ 0.0909f, 0.3793f, -0.8159f, -0.0412f, -1.2837f, 1.4417f, -0.6355f },
	{ 0.1364f, 0.4012f, -0.9630f, 0.0405f, -1.3175f, 1.0258f, -0.8728f },
	{ 0.1818f, 0.3996f, -0.9988f, 0.0757f, -1.2118f, 0.4167f, -0.3584f },
	{ 0.2273f, 0.3898f, -0.9630f, 0.0814f, -1.0657f, -0.1680f, 0.1880f },
	{ 0.2727f, 0.3760f, -0.8954f, 0.0701f, -0.8995f, -0.5884f, 0.3382f },
	{ 0.3182f, 0.3485f, -0.8000f, 0.0235f, -0.6875f, -0.8848f, 0.3164f },
	{ 0.3636f, 0.2982f, -0.6768f, -0.0809f, -0.4391f, -1.0591f, 0.2557f },
	{ 0.4091f, 0.2082f, -0.6052f, -0.4860f, 0.3073f, -0.5870f, 0.5732f },
	{ 0.4545f, 0.0525f, -0.3547f, -0.2262f, 2.0206f, -0.3567f, 1.4395f },
	{ 0.5000f, -0.1227f, 0.0826f, 0.1279f, 3.2846f, -0.4411f, 1.9408f },
	{ 0.5455f, -0.2679f, 0.5120f, 0.3436f, 3.0674f, -0.4832f, 1.6561f },
	{ 0.5909f, -0.3676f, 0.8141f, 0.4854f, 2.5135f, -0.5691f, 0.9542f },
	{ 0.6364f, -0.4139f, 0.9533f, 0.5127f, 1.7572f, -0.6584f, 0.2094f },
	{ 0.6818f, -0.4285f, 1.0208f, 0.4582f, 0.9564f, -0.7320f, -0.3104f },
	{ 0.7273f, -0.4203f, 1.0328f, 0.3606f, 0.1983f, -0.7209f, -0.5836f },
	{ 0.7727f, -0.3952f, 1.0049f, 0.2460f, -0.4307f, -0.5983f, -0.7337f },
	{ 0.8182f, -0.3611f, 0.9135f, 0.0837f, -0.9496f, -0.3804f, -0.8936f },
	{ 0.8636f, -0.3238f, 0.7744f, -0.1819f, -1.3242f, -0.0969f, -1.0458f },
	{ 0.9091f, -0.2225f, 0.5120f, -0.6483f, -1.2657f, 0.7050f, -1.3086f },
	{ 0.9545f, -0.0295f, 0.1621f, -0.5950f, -1.0506f, 1.4973f, -1.1685f },
};

static const FGrappleMotionKey GSprintKeys[] =
{
	{ 0.0000f, 0.1629f, -1.4809f, 0.6752f, -0.1649f, 0.3285f, -1.1328f },
	{ 0.0556f, 0.0793f, -1.2692f, 0.8764f, 1.3827f, -1.5403f, -0.7201f },
	{ 0.1111f, 0.0092f, -1.0294f, 0.9021f, 2.4369f, -2.9967f, -0.5776f },
	{ 0.1667f, -0.0603f, -0.7566f, 0.6323f, 2.9919f, -3.9053f, -0.4514f },
	{ 0.2222f, -0.1327f, -0.4121f, -0.2656f, 3.3204f, -4.3276f, 0.0289f },
	{ 0.2778f, -0.1997f, 0.1491f, -0.2246f, 3.7039f, -4.2921f, 1.1624f },
	{ 0.3333f, -0.2515f, 0.8359f, 0.0328f, 4.0962f, -3.6564f, 3.1037f },
	{ 0.3889f, -0.2429f, 1.2661f, 0.1995f, 2.7667f, -2.0363f, 2.8239f },
	{ 0.4444f, -0.1653f, 1.2733f, 0.1626f, 0.2234f, -0.0937f, 2.0227f },
	{ 0.5000f, -0.0910f, 1.0983f, 0.0599f, -1.5671f, 1.1860f, 1.1926f },
	{ 0.5556f, -0.0545f, 1.0234f, -0.0193f, -2.2151f, 1.6801f, 0.8188f },
	{ 0.6111f, -0.0165f, 0.9288f, -0.1233f, -2.6202f, 2.0661f, 0.7536f },
	{ 0.6667f, 0.0300f, 0.7855f, -0.3411f, -2.8040f, 2.4101f, 0.6242f },
	{ 0.7222f, 0.0902f, 0.5637f, -1.2009f, -2.8083f, 2.7971f, 0.0467f },
	{ 0.7778f, 0.1537f, 0.0894f, -1.0008f, -2.5500f, 3.4872f, -1.6816f },
	{ 0.8333f, 0.2128f, -0.5176f, -0.5915f, -2.4386f, 3.6335f, -2.9633f },
	{ 0.8889f, 0.2453f, -1.0860f, -0.1142f, -2.2077f, 3.1712f, -2.8962f },
	{ 0.9444f, 0.2307f, -1.4618f, 0.3404f, -1.5463f, 2.0886f, -2.1546f },
};

static const FGrappleMotionKey GJumpStartKeys[] =
{
	{ 0.0000f, -0.0166f, -0.1080f, -1.0817f, -0.7915f, -1.0078f, 0.2368f },
	{ 0.0625f, 0.0142f, -0.2307f, -1.7822f, -0.9550f, -1.9835f, 0.3850f },
	{ 0.1250f, 0.0667f, -0.2517f, -1.0932f, 1.4360f, -2.4045f, -0.2427f },
	{ 0.1875f, 0.0498f, -0.1439f, 0.7537f, 5.2607f, -3.1712f, -1.4676f },
	{ 0.2500f, -0.1154f, 0.0567f, 2.4096f, 8.1774f, -4.4025f, -2.7681f },
	{ 0.3125f, -0.4073f, 0.2364f, 3.6023f, 8.8999f, -5.3407f, -3.8096f },
	{ 0.3750f, -0.7485f, 0.3442f, 4.1407f, 8.4124f, -5.7674f, -4.3942f },
	{ 0.4375f, -1.0742f, 0.5089f, 4.0770f, 6.7848f, -6.6798f, -4.5429f },
	{ 0.5000f, -1.2889f, 0.7515f, 3.6659f, 3.8434f, -8.2000f, -4.3963f },
	{ 0.5625f, -1.3815f, 1.0120f, 3.0638f, 0.3278f, -9.8459f, -3.9620f },
	{ 0.6250f, -1.4247f, 1.2127f, 2.4038f, -3.0149f, -11.1526f, -3.3705f },
	{ 0.6875f, -1.4448f, 1.2786f, 1.8364f, -5.4794f, -11.6222f, -2.8960f },
	{ 0.7500f, -1.4602f, 1.2456f, 1.3906f, -7.0396f, -11.4384f, -2.6293f },
	{ 0.8125f, -1.4726f, 1.2097f, 1.0084f, -8.1382f, -11.2329f, -2.4683f },
	{ 0.8750f, -1.4865f, 1.1827f, 0.7132f, -8.7960f, -11.0773f, -2.3921f },
	{ 0.9375f, -1.4988f, 1.1618f, 0.4932f, -9.1362f, -10.9662f, -2.3733f },
	{ 1.0000f, -1.5096f, 1.1528f, 0.3600f, -9.2632f, -10.9034f, -2.3905f },
};

static const FGrappleMotionKey GAirLoopKeys[] =
{
	{ 0.0000f, -1.5128f, 1.1465f, 0.3187f, -9.2786f, -10.8806f, -2.4017f },
	{ 0.0625f, -1.5151f, 1.1586f, 0.2842f, -9.3415f, -11.1162f, -1.9920f },
	{ 0.1250f, -1.5702f, 1.2569f, 0.2254f, -9.3167f, -11.4813f, -1.9131f },
	{ 0.1875f, -1.5555f, 1.2224f, 0.2228f, -9.4313f, -11.3866f, -2.0328f },
	{ 0.2500f, -1.5359f, 1.2514f, 0.4520f, -9.4629f, -11.3647f, -1.7089f },
	{ 0.3125f, -1.5244f, 1.2729f, 0.5452f, -9.5587f, -11.6892f, -1.8046f },
	{ 0.3750f, -1.5590f, 1.2572f, 0.4062f, -9.4593f, -11.5859f, -1.5098f },
	{ 0.4375f, -1.5249f, 1.2036f, 0.4372f, -9.5975f, -11.3396f, -1.2002f },
	{ 0.5000f, -1.5001f, 1.2440f, 0.4549f, -9.6678f, -11.5184f, -1.1013f },
	{ 0.5625f, -1.5412f, 1.2298f, 0.4317f, -9.2792f, -11.3672f, -1.0865f },
	{ 0.6250f, -1.5516f, 1.2043f, 0.3768f, -9.3908f, -11.3904f, -1.2815f },
	{ 0.6875f, -1.5161f, 1.1853f, 0.3924f, -9.4180f, -11.1751f, -1.4698f },
	{ 0.7500f, -1.5294f, 1.2124f, 0.3726f, -9.3221f, -11.3972f, -1.6768f },
	{ 0.8125f, -1.5379f, 1.1896f, 0.3663f, -9.2924f, -11.1920f, -2.0381f },
	{ 0.8750f, -1.5657f, 1.1674f, 0.2521f, -9.3915f, -11.1104f, -2.3923f },
	{ 0.9375f, -1.5721f, 1.1560f, 0.2452f, -9.2357f, -10.9934f, -2.4931f },
};

static const FGrappleMotionKey GEquipKeys[] =
{
	{ 0.0000f, -49.8218f, 18.4514f, -44.8754f, 72.9354f, 16.9562f, 30.3029f },
	{ 0.0667f, -11.3536f, 10.2347f, -7.9630f, 36.5466f, 40.0868f, 39.2643f },
	{ 0.1333f, -9.0884f, 9.7531f, -5.0257f, 36.0265f, 39.9449f, 46.0163f },
	{ 0.2000f, -8.6982f, 9.0998f, -3.6570f, 35.8733f, 39.8878f, 48.0375f },
	{ 0.2667f, -5.3679f, 7.7556f, -0.8233f, 29.0411f, 33.4417f, 42.7304f },
	{ 0.3333f, -2.7102f, 6.4518f, 0.8385f, 16.4634f, 22.2166f, 33.7359f },
	{ 0.4000f, -2.2976f, 3.6779f, 0.6731f, 0.1644f, 9.7266f, 25.6530f },
	{ 0.4667f, -2.3735f, 1.3516f, 0.1077f, -10.1310f, 1.3626f, 17.9732f },
	{ 0.5333f, -2.8735f, 1.0199f, -0.1469f, -8.4013f, -0.0451f, 11.8210f },
	{ 0.6000f, -2.3628f, 0.7501f, -0.2906f, -4.9986f, -0.9914f, 6.5484f },
	{ 0.6667f, -1.8481f, 0.5109f, -0.2723f, -1.0893f, -1.5558f, 2.1645f },
	{ 0.7333f, -1.3345f, 0.3059f, -0.0600f, 2.1311f, -1.8220f, -0.8386f },
	{ 0.8000f, -0.8636f, 0.1944f, 0.1478f, 3.4699f, -1.8875f, -1.9528f },
	{ 0.8667f, -0.4879f, 0.1493f, 0.1603f, 2.9284f, -1.5938f, -1.6465f },
	{ 0.9333f, -0.2192f, 0.0830f, 0.1038f, 1.7367f, -0.9470f, -0.9735f },
	{ 1.0000f, -0.0556f, 0.0247f, 0.0338f, 0.5448f, -0.2992f, -0.3015f },
};

	FGrappleViewmodelOffset SampleKeys(const FGrappleMotionKey* Keys, int32 Count, float Phase, bool bLoop)
	{
		FGrappleViewmodelOffset Out;
		if (Count <= 0)
		{
			return Out;
		}
		Phase = FMath::Clamp(Phase, 0.f, 1.f);
		int32 Index = 0;
		while (Index + 1 < Count && Phase > Keys[Index + 1].Phase)
		{
			++Index;
		}
		const int32 NextIndex = (Index + 1 < Count) ? (Index + 1) : (bLoop ? 0 : Count - 1);
		const float T0 = Keys[Index].Phase;
		float T1 = Keys[NextIndex].Phase;
		if (bLoop && NextIndex == 0)
		{
			T1 += 1.f;
		}
		const float Alpha = (T1 > T0) ? FMath::Clamp((Phase - T0) / (T1 - T0), 0.f, 1.f) : 1.f;
		Out.Forward = FMath::Lerp(Keys[Index].Forward, Keys[NextIndex].Forward, Alpha);
		Out.Right = FMath::Lerp(Keys[Index].Right, Keys[NextIndex].Right, Alpha);
		Out.Up = FMath::Lerp(Keys[Index].Up, Keys[NextIndex].Up, Alpha);
		Out.Pitch = FMath::Lerp(Keys[Index].Pitch, Keys[NextIndex].Pitch, Alpha);
		Out.Yaw = FMath::Lerp(Keys[Index].Yaw, Keys[NextIndex].Yaw, Alpha);
		Out.Roll = FMath::Lerp(Keys[Index].Roll, Keys[NextIndex].Roll, Alpha);
		return Out;
	}
}

FGrappleViewmodelOffset GrappleViewmodelMotion::SampleRun(float Phase, bool bSprint)
{
	Phase = Phase - FMath::FloorToFloat(Phase);
	if (bSprint)
	{
		return SampleKeys(GSprintKeys, UE_ARRAY_COUNT(GSprintKeys), Phase, true);
	}
	return SampleKeys(GRunFwdKeys, UE_ARRAY_COUNT(GRunFwdKeys), Phase, true);
}

FGrappleViewmodelOffset GrappleViewmodelMotion::SampleJumpStart(float Age)
{
	const float Phase = FMath::Clamp(Age / JumpStartDuration, 0.f, 1.f);
	return SampleKeys(GJumpStartKeys, UE_ARRAY_COUNT(GJumpStartKeys), Phase, false);
}

FGrappleViewmodelOffset GrappleViewmodelMotion::SampleAirLoop(float Phase)
{
	Phase = Phase - FMath::FloorToFloat(Phase);
	return SampleKeys(GAirLoopKeys, UE_ARRAY_COUNT(GAirLoopKeys), Phase, true);
}

FGrappleViewmodelOffset GrappleViewmodelMotion::SampleEquip(float Age)
{
	const float Phase = FMath::Clamp(Age / EquipDuration, 0.f, 1.f);
	return SampleKeys(GEquipKeys, UE_ARRAY_COUNT(GEquipKeys), Phase, false);
}
