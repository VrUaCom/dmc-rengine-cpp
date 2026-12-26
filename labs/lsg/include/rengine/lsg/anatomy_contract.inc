#ifndef RENGINE_LSG_ANATOMY_CONTRACT_INC
#define RENGINE_LSG_ANATOMY_CONTRACT_INC

// Limb and neck DNA. Coordinates are carrier-space metres: centred on the body bounds and
// normalised to a 1.75 m carrier. Both the C++ reference and the vertex shaders use these.
#ifdef __cplusplus
#define RENGINE_ANATOMY_F32_IMPL(x) x##f
#define RENGINE_ANATOMY_F32(x) RENGINE_ANATOMY_F32_IMPL(x)
#else
#define RENGINE_ANATOMY_F32(x) x
#endif

#define RENGINE_ANATOMY_FLOOR_Y RENGINE_ANATOMY_F32(-0.875)

// Legs grow from the floor up to the hip; the torso gives the same length back before the
// neck, so limb_length changes proportion and never total height or foot contact.
#define RENGINE_ANATOMY_HIP_HEIGHT RENGINE_ANATOMY_F32(0.910)
#define RENGINE_ANATOMY_TORSO_TOP_HEIGHT RENGINE_ANATOMY_F32(1.475)

// Arms grow away from the shoulder.
#define RENGINE_ANATOMY_ARM_X0 RENGINE_ANATOMY_F32(0.130)
#define RENGINE_ANATOMY_ARM_X1 RENGINE_ANATOMY_F32(0.220)
#define RENGINE_ANATOMY_ARM_Y0 RENGINE_ANATOMY_F32(-0.100)
#define RENGINE_ANATOMY_ARM_Y1 RENGINE_ANATOMY_F32(0.050)
#define RENGINE_ANATOMY_SHOULDER_X RENGINE_ANATOMY_F32(0.170)
#define RENGINE_ANATOMY_SHOULDER_Y RENGINE_ANATOMY_F32(0.515)
#define RENGINE_ANATOMY_SHOULDER_Z RENGINE_ANATOMY_F32(-0.100)

// The neck lifts everything above it, so the whole head (eyes included) moves rigidly.
#define RENGINE_ANATOMY_NECK_Y0 RENGINE_ANATOMY_F32(0.508)
#define RENGINE_ANATOMY_NECK_Y1 RENGINE_ANATOMY_F32(0.639)

#endif
