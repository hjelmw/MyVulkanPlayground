#ifndef BINDLESS_GLSL
#define BINDLESS_GLSL

// Global bindless arrays and the push constants holding the slots in them. Same layout for every shader, see CBindlessTable.
// Include after #version. A shader with its own push constants defines NODE_PUSH_CONSTANTS_TYPE before including this
// (e.g. #define NODE_PUSH_CONSTANTS_TYPE SGeometryPushConstants) and reads them through SNode. Only one push_constant block is
// allowed per entry point so the node struct has to be a member of this block, right after the bindless indices

#extension GL_EXT_nonuniform_qualifier : require // Needed to index the unsized descriptor arrays

#include "ShaderConstants.hpp"

layout (set = 0, binding = 0, rgba8) uniform image2D StorageImages[];
layout (set = 0, binding = 1) uniform sampler2D SampledImages[];

#ifdef NODE_PUSH_CONSTANTS_TYPE
layout (push_constant) uniform PushConstants { SBindlessPushConstants SBindless; NODE_PUSH_CONSTANTS_TYPE SNode; };
#else
layout (push_constant) uniform PushConstants { SBindlessPushConstants SBindless; };
#endif

#define SceneColorStorage StorageImages[SBindless.m_SceneColorStorageIndex]
#define SceneColor        SampledImages[SBindless.m_SceneColorIndex]
#define GBufferPositions  SampledImages[SBindless.m_GBufferPositionsIndex]
#define GBufferNormals    SampledImages[SBindless.m_GBufferNormalsIndex]
#define GBufferAlbedo     SampledImages[SBindless.m_GBufferAlbedoIndex]
#define GBufferDepth      SampledImages[SBindless.m_GBufferDepthIndex]
#define ShadowMap         SampledImages[SBindless.m_ShadowMapIndex]
#define Atmospherics      SampledImages[SBindless.m_AtmosphericsIndex]

#endif
