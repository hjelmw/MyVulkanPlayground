#pragma once

#define UNPACK(...) __VA_ARGS__
#define POSITION(x, y, z)   (x, y, z)
#define ROTATION(x, y, z)   (x, y, z)
#define SCALE(x, y, z) (x, y, z)

#define ADD_MODEL(modelpath, texturepath, position, rotation, scale) \
	do { \
		graphicsEngine.AddModelFromFilepath(modelpath); \
		graphicsEngine.SetModelTexture(texturepath); \
		graphicsEngine.SetModelPosition(UNPACK position); \
		graphicsEngine.SetModelRotation(UNPACK rotation); \
		graphicsEngine.SetModelScaling(UNPACK scale); \
		graphicsEngine.PushModel(); \
	} while (0)

#define DIRECTION(x, y, z) (x, y, z)

#define ADD_LIGHT(lightType, position, direction, intensity) \
	do { \
		graphicsEngine.AddLightSource(lightType); \
		graphicsEngine.SetLightPosition(UNPACK position); \
		graphicsEngine.SetLightDirection(UNPACK direction); \
		graphicsEngine.SetLightIntensity(intensity); \
		graphicsEngine.PushLight(); \
	} while (0)

using namespace NVulkanEngine;

void SetupModels(CVulkanGraphicsEngine& graphicsEngine)
{
	ADD_MODEL("models/Box.obj",  "textures/statue.jpg", POSITION(0.0f, 800.0f, -200.0f),      ROTATION(45.0f, 0.0f, 45.0f), SCALE(40.0f, 40.0f, 40.0f));
	ADD_MODEL("models/Box.obj",  "textures/statue.jpg", POSITION(150.0f, 600.0f, 500.0f),     ROTATION(45.0f, 0.0f, 45.0f), SCALE(30.0f, 30.0f, 30.0f));
	ADD_MODEL("models/Floor.obj","textures/box.png",    POSITION(0.0f, -10.0f, 0.0f),         ROTATION(0.0f, 0.0f, 0.0f),   SCALE(90.0f, 1.0f, 90.0f));
	ADD_MODEL("models/BigSphere.obj", "",               POSITION(0.0f, 1500.0f, 80.0f),       ROTATION(0.0f, 0.0f, 0.0f),   SCALE(15.0f, 15.0f, 15.0f));
	ADD_MODEL("models/NewShip.obj", "",                 POSITION(1800.0f, 1000.0f, -1000.0f), ROTATION(0.0f, 0.0f, 0.0f),   SCALE(15.0f, 15.0f, 15.0f));
}

void SetupLights(CVulkanGraphicsEngine& graphicsEngine)
{
	ADD_LIGHT(ELightType::SUN,   POSITION(0.0f, 0.0f, 0.0f),     DIRECTION(0.0f, -1.0f, 0.0f), 100.0f);
	ADD_LIGHT(ELightType::POINT, POSITION(0.0f, 1000.0f, 30.0f), DIRECTION(0.0f, -1.0f, 0.0f), 100.0f);
}

void SetupScene(CVulkanGraphicsEngine& graphicsEngine)
{
	SetupModels(graphicsEngine);
	SetupLights(graphicsEngine);
}
