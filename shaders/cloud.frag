#version 450

// Raymarched volumetric clouds. Drawn over the lit scene and blended on top of it (premultiplied alpha).
// The clouds are a handful of soft ellipsoids, see SEnvironment::m_CloudClusters, that get their shape from noise.
// Every ray only marches through the range where it is inside one of the ellipsoids and stops at whatever is in the G-buffer,
// so geometry behind a cloud is covered by it while geometry in front is not

#define NODE_PUSH_CONSTANTS_TYPE SCloudPushConstants
#include "Bindless.glsl"

layout (set = 0, binding = 2) uniform CloudUniforms { SCloudFragmentUniforms m_Data; } CloudBuffers[];

#define SCloudConstants CloudBuffers[SNode.m_CloudBufferIndex].m_Data

layout (location = 0) in  vec2 inUV;
layout (location = 1) in  vec3 inCameraRayDir;
layout (location = 0) out vec4 outFragColor;

#define M_PI 3.1415926535897932384626433832795

const float CLOUD_SQUASH = 1.7f; // The volumes are this much flatter than they are wide

float Hash13(vec3 p)
{
	p = fract(p * 0.1031f);
	p += dot(p, p.zyx + 31.32f);
	return fract((p.x + p.y) * p.z);
}

float ValueNoise(vec3 x)
{
	vec3 cell = floor(x);
	vec3 f    = fract(x);
	f = f * f * (3.0f - 2.0f * f);

	float n000 = Hash13(cell + vec3(0.0f, 0.0f, 0.0f));
	float n100 = Hash13(cell + vec3(1.0f, 0.0f, 0.0f));
	float n010 = Hash13(cell + vec3(0.0f, 1.0f, 0.0f));
	float n110 = Hash13(cell + vec3(1.0f, 1.0f, 0.0f));
	float n001 = Hash13(cell + vec3(0.0f, 0.0f, 1.0f));
	float n101 = Hash13(cell + vec3(1.0f, 0.0f, 1.0f));
	float n011 = Hash13(cell + vec3(0.0f, 1.0f, 1.0f));
	float n111 = Hash13(cell + vec3(1.0f, 1.0f, 1.0f));

	return mix(mix(mix(n000, n100, f.x), mix(n010, n110, f.x), f.y),
	           mix(mix(n001, n101, f.x), mix(n011, n111, f.x), f.y), f.z);
}

float Fbm(vec3 p, int octaves)
{
	float amplitude = 0.5f;
	float sum       = 0.0f;
	for (int i = 0; i < octaves; i++)
	{
		sum       += amplitude * ValueNoise(p);
		p          = p * 2.03f + vec3(17.1f, 3.7f, 9.2f);
		amplitude *= 0.5f;
	}
	return sum / (1.0f - exp2(-float(octaves))); // Back to the 0 to 1 range, whatever the number of octaves
}

// 0 to 1, how much cloud there is at the point. Multiplied with m_Density to get the extinction
float CloudDensity(vec3 p, int octaves)
{
	float shape = 0.0f;
	for (int i = 0; i < SCloudConstants.m_NumClusters; i++)
	{
		vec4  cluster = SCloudConstants.m_Clusters[i];
		vec3  offset  = (p - cluster.xyz) * vec3(1.0f, CLOUD_SQUASH, 1.0f) / cluster.w;
		shape = max(shape, 1.0f - smoothstep(0.0f, 1.0f, length(offset)));
	}

	if (shape <= 0.0f)
		return 0.0f;

	// The noise drifts slowly so the clouds boil a little
	vec3  noisePosition = p * 0.0021f + vec3(SCloudConstants.m_Time * 0.010f, SCloudConstants.m_Time * 0.004f, SCloudConstants.m_Time * 0.007f);
	float noise         = Fbm(noisePosition, octaves);

	// Noise eats away the thin outer part of the volume, so the middle is solid and the rim is wispy
	return clamp(shape * 1.5f - (1.0f - noise) * 0.75f, 0.0f, 1.0f);
}

float HenyeyGreenstein(float cosTheta, float g)
{
	float gg = g * g;
	return (1.0f - gg) / (4.0f * M_PI * pow(1.0f + gg - 2.0f * g * cosTheta, 1.5f));
}

void main()
{
	const vec3 rayOrigin    = SCloudConstants.m_CameraPosition;
	const vec3 rayDirection = normalize(inCameraRayDir);

	// How far the ray goes before it hits something that was already drawn
	float sceneDistance = SCloudConstants.m_MaxDistance;
	if (texture(GBufferDepth, inUV).r < 0.99999f)
	{
		sceneDistance = min(distance(texture(GBufferPositions, inUV).xyz, rayOrigin), sceneDistance);
	}

	// Range where the ray is inside the bounding sphere of any of the volumes
	float rangeStart = 1e30f;
	float rangeEnd   = 0.0f;
	for (int i = 0; i < SCloudConstants.m_NumClusters; i++)
	{
		vec4  cluster = SCloudConstants.m_Clusters[i];
		vec3  toRay   = rayOrigin - cluster.xyz;
		float b       = dot(toRay, rayDirection);
		float c       = dot(toRay, toRay) - cluster.w * cluster.w;
		float h       = b * b - c;
		if (h > 0.0f)
		{
			h = sqrt(h);
			if (-b + h > 0.0f)
			{
				rangeStart = min(rangeStart, max(-b - h, 0.0f));
				rangeEnd   = max(rangeEnd, -b + h);
			}
		}
	}

	rangeEnd = min(rangeEnd, sceneDistance);
	if (rangeStart >= rangeEnd)
	{
		outFragColor = vec4(0.0f);
		return;
	}

	const int   numSteps      = SCloudConstants.m_NumSteps;
	const float stepLength    = (rangeEnd - rangeStart) / float(numSteps);
	const float extinction    = SCloudConstants.m_Density;
	const vec3  lightDir      = normalize(SCloudConstants.m_LightDirection);

	// Silver lining when looking toward the light, plus a bit of back scattering
	const float cosTheta = dot(rayDirection, lightDir);
	const float phase    = clamp(4.0f * M_PI * mix(HenyeyGreenstein(cosTheta, 0.6f), HenyeyGreenstein(cosTheta, -0.3f), 0.3f), 0.35f, 4.0f);

	// Offsetting every ray differently turns the banding from the big steps into noise
	const float dither = fract(52.9829189f * fract(dot(gl_FragCoord.xy, vec2(0.06711056f, 0.00583715f))));

	float transmittance = 1.0f;
	vec3  scattered     = vec3(0.0f);

	float distanceAlongRay = rangeStart + stepLength * dither;
	for (int step = 0; step < numSteps; step++)
	{
		const vec3  samplePosition = rayOrigin + rayDirection * distanceAlongRay;
		const float density        = CloudDensity(samplePosition, 4);

		if (density > 0.002f)
		{
			// How much cloud is between the sample and the light. Steps get longer so a few reach far
			float lightDepth  = 0.0f;
			float lightOffset = 0.0f;
			for (int lightStep = 0; lightStep < SCloudConstants.m_NumLightSteps; lightStep++)
			{
				const float lightStepLength = 90.0f * float(1 << lightStep);
				lightOffset += lightStepLength * 0.5f;
				lightDepth  += CloudDensity(samplePosition + lightDir * lightOffset, 2) * lightStepLength;
				lightOffset += lightStepLength * 0.5f;
			}

			// The second term is the light that scatters around inside the cloud, it keeps the dark side from going black
			const float lightTransmittance = max(exp(-lightDepth * extinction), 0.3f * exp(-lightDepth * extinction * 0.2f));

			const vec3 directLight  = SCloudConstants.m_LightColor * SCloudConstants.m_LightIntensity * lightTransmittance * phase;
			const vec3 ambientLight = SCloudConstants.m_AmbientColor * SCloudConstants.m_AmbientIntensity * 2.4f;

			const float sampleTransmittance = exp(-density * extinction * stepLength);
			scattered     += transmittance * (1.0f - sampleTransmittance) * (directLight + ambientLight);
			transmittance *= sampleTransmittance;

			if (transmittance < 0.01f)
				break;
		}

		distanceAlongRay += stepLength;
	}

	float alpha = 1.0f - transmittance;

	// Far clouds melt into the fog and finally fade out so they never pop in
	const float middleDistance = 0.5f * (rangeStart + rangeEnd);
	const float fog            = clamp(1.0f - exp(-middleDistance * SCloudConstants.m_FogDensity), 0.0f, 1.0f);
	const float fade           = 1.0f - smoothstep(0.65f * SCloudConstants.m_MaxDistance, SCloudConstants.m_MaxDistance, rangeStart);

	scattered = mix(scattered, SCloudConstants.m_FogColor * alpha, fog);

	outFragColor = vec4(scattered, alpha) * fade;
}
