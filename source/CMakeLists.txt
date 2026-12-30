add_executable(gta_sa WIN32
	Network/Checkpoints.cpp
	Core/Archive/ArchiveFiles.cpp
	Core/Archive/ArchiveFS.cpp
	Core/Archive/KeyPair.cpp
	Core/Archive/Signer.cpp
	Core/Archive/TinyEncrypt.cpp
	Network/Pools/ActorPool.cpp
	Network/Pools/GangZonePool.cpp
	Network/Pools/LabelPool.cpp
	Network/LocalPlayer.cpp
	Network/Pools/MenuPool.cpp
	Network/NetGame.cpp
	Network/CustomModels/CustomModels.cpp
	Network/CustomModels/ModelFile.cpp
	Network/Offline.cpp
	Network/NetRPC.cpp
	Animation/PedAnims.cpp
	Peds/PedSpecialActions.cpp
	Core/Maths/GameQuaternion.cpp
	Weapons/PedShots.cpp
	World/Objects/ObjectMaterial.cpp
	Peds/PedAttachments.cpp
	Audio/Hardware/AEAudioMixer.cpp
	Audio/Hardware/AEUserTrackDecoder.cpp
	Audio/AudioStream.cpp
	Network/Pools/ObjectPool.cpp
	Network/Pools/PickupPool.cpp
	Network/Pools/PlayerPool.cpp
	Network/RemotePlayer.cpp
	Network/Transport/NetClient.cpp
	Network/Transport/NetMessages.cpp
	Network/Transport/NetSend.cpp
	Network/RpcQueue.cpp
	Network/ScriptRPC.cpp
	Network/SyncRecord.cpp
	Network/Pools/TextDrawPool.cpp
	Network/Pools/VehiclePool.cpp
	Animation/AnimBlendAssocGroup.cpp
	Animation/AnimBlendAssociation.cpp
	Animation/AnimBlendClumpData.cpp
	Animation/AnimBlendHierarchy.cpp
	Animation/AnimBlendNode.cpp
	Animation/AnimBlendSequence.cpp
	Animation/AnimBlendUpdate.cpp
	Animation/AnimManager.cpp
	Animation/AnimManagerData.cpp
	Animation/RpAnimBlend.cpp
	Animation/RpAnimBlendClump.cpp
	Audio/Radio/AEAmbienceTrackManager.cpp
	Audio/Hardware/AEAudioChannel.cpp
	Audio/Entities/AEAudioEntity.cpp
	Audio/AEAudioEnvironment.cpp
	Audio/Hardware/AEAudioHardware.cpp
	Audio/Hardware/AEAudioUtility.cpp
	Audio/Entities/AECollisionAudioEntity.cpp
	Audio/Hardware/AEDataStream.cpp
	Audio/Entities/AEDoorAudioEntity.cpp
	Audio/Entities/AEExplosionAudioEntity.cpp
	Audio/Entities/AEFireAudioEntity.cpp
	Audio/Entities/AEFrontendAudioEntity.cpp
	Audio/Entities/AEGlobalWeaponAudioEntity.cpp
	Audio/Hardware/AEBankLoader.cpp
	Audio/Hardware/AETrackLoader.cpp
	Audio/Entities/AEPedAudioEntity.cpp
	Audio/Entities/AEPedSpeechAudioEntity.cpp
	Audio/Entities/AEPoliceScannerAudioEntity.cpp
	Audio/Entities/AEPedWeaponAudioEntity.cpp
	Audio/Radio/AERadioTrackManager.cpp
	Audio/Entities/AEScriptAudioEntity.cpp
	Audio/Hardware/AESmoothFadeThread.cpp
	Audio/AESoundManager.cpp
	Audio/Hardware/AEStaticChannel.cpp
	Audio/Hardware/AEStreamingChannel.cpp
	Audio/Hardware/AEStreamingDecoder.cpp
	Audio/Hardware/AEStreamThread.cpp
	Audio/Hardware/AEStreamTransformer.cpp
	Audio/Entities/AETwinLoopSoundManager.cpp
	Audio/Radio/AEUserRadioTrackManager.cpp
	Audio/Entities/AEVehicleAudioEntity.cpp
	Audio/Hardware/AEVorbisDecoder.cpp
	Audio/Entities/AEWaterCannonAudioEntity.cpp
	Audio/Entities/AEWeaponAudioEntity.cpp
	Audio/Entities/AEWeatherAudioEntity.cpp
	Audio/AudioEngine.cpp
	Audio/AudioZones.cpp
	World/Buildings/Building.cpp
	World/Buildings/IplStore.cpp
	World/Buildings/RemovedBuildings.cpp
	Peds/Clothes/Clothes.cpp
	Peds/Clothes/ClothesBuilder.cpp
	Collision/ColBox.cpp
	Collision/ColBvh.cpp
	Collision/ColLine.cpp
	Collision/ColLoader.cpp
	Collision/Collision.cpp
	Collision/CollisionCrowd.cpp
	Collision/CollisionGrid.cpp
	Collision/CollisionPlugin.cpp
	Collision/ColModel.cpp
	Collision/ColPoint.cpp
	Collision/ColSphere.cpp
	Collision/ColStore.cpp
	Collision/ColTriangle.cpp
	Collision/TempColModels.cpp
	Vehicles/DriverlessControl.cpp
	World/EntryExits.cpp
	Peds/Respawn.cpp
	World/Garages.cpp
	World/PathFind.cpp
	World/Pickups.cpp
	Scripts/Script.cpp
	Scripts/Script2.cpp
	Scripts/Script3.cpp
	Scripts/Script4.cpp
	Scripts/Script5.cpp
	Scripts/Script6.cpp
	Scripts/Script7.cpp
	Scripts/Script8.cpp
	Scripts/Script9.cpp
	Scripts/Script10.cpp
	Scripts/Script11.cpp
	Scripts/Script12.cpp
	Scripts/Script13.cpp
	FrontEnd/OnscreenTimer.cpp
	Peds/Route.cpp
	World/Shopping.cpp
	Scripts/Native/World.cpp
	World/TrafficLights.cpp
	World/Camera/Camera.cpp
	World/Weather/Clock.cpp
	Peds/Input/ControllerConfig.cpp
	Core/Directory.cpp
	Core/Exceptions.cpp
	World/Objects/Dummy.cpp
	World/Entity/Entity.cpp
	World/EntryInfoList.cpp
	GUI/Menu/ExtraSettings.cpp
	World/Streaming/FileLoader.cpp
	Core/FileMgr.cpp
	World/Fire.cpp
	World/Game.cpp
	Core/KeyGen.cpp
	Core/StbImage.cpp
	Core/Console.cpp
	Core/IniFile.cpp
	Core/Log.cpp
	Core/SHA1.cpp
	Core/CRC32.cpp
	App/Frame.cpp
	Peds/Input/Pad.cpp
	World/Entity/Physical.cpp
	World/Entity/Placeable.cpp
	Peds/Player.cpp
	World/Pools.cpp
	Core/Templates/PtrList.cpp
	Core/Templates/QuadTree.cpp
	Core/Threading/JobManager.cpp
	Core/Threading/Thread.cpp
	World/References.cpp
	World/Scene/Renderer.cpp
	World/Ropes.cpp
	Peds/Stats.cpp
	Collision/SurfaceTable.cpp
	World/Weather/TimeCycle.cpp
	Core/Timer.cpp
	World/World.cpp
	World/WorldTick.cpp
	World/Zones.cpp
	World/Camera/ScriptCamera.cpp
	World/Scene/Effects/Fx.cpp
	World/Scene/Effects/FxEmitter.cpp
	World/Scene/Effects/FxInfo.cpp
	World/Scene/Effects/FxInterp.cpp
	Core/Templates/ItemList.cpp
	World/Scene/Effects/FxLoad.cpp
	World/Scene/Effects/FxManager.cpp
	World/Scene/Effects/FxMem.cpp
	World/Scene/Effects/FxPrim.cpp
	World/Scene/Effects/FxSystem.cpp
	World/Scene/Effects/FxUtils.cpp
	World/Scene/Effects/Skidmarks.cpp
	World/Scene/Effects/SpecialFX.cpp
	World/Scene/Effects/WaterCannon.cpp
	Peds/Events/EventHandler.cpp
	Peds/Events/EventGroup.cpp
	Peds/Events/Events.cpp
	FrontEnd/Frontend.cpp
	FrontEnd/Frontend_PC.cpp
	FrontEnd/Hud.cpp
	FrontEnd/LoadingScreen.cpp
	FrontEnd/Menus.cpp
	FrontEnd/MenuSettings.cpp
	FrontEnd/MenuSystem.cpp
	FrontEnd/Radar.cpp
	ModLoader/DataMerge.cpp
	ModLoader/DataTraits.cpp
	ModLoader/ModAudio.cpp
	ModLoader/ModFiles.cpp
	ModLoader/ModLoader.cpp
	ModLoader/ModRefresh.cpp
	ModLoader/ModStreaming.cpp
	ModLoader/ModLoaderMenu.cpp
	Plugins/PluginApi.cpp
	Plugins/PluginCamera.cpp
	Plugins/PluginGui.cpp
	Plugins/PluginManager.cpp
	Plugins/PluginPeds.cpp
	Plugins/PluginSamp.cpp
	Plugins/PluginScreen.cpp
	Plugins/PluginVehicles.cpp
	Plugins/PluginWorld.cpp
	World/Interiors/FurnitureManager.cpp
	World/Interiors/Interior.cpp
	World/Interiors/InteriorBedroom.cpp
	World/Interiors/InteriorGroup.cpp
	World/Interiors/InteriorKitchen.cpp
	World/Interiors/InteriorLounge.cpp
	World/Interiors/InteriorManager.cpp
	World/Interiors/InteriorOffice.cpp
	World/Interiors/InteriorShop.cpp
	Core/CdStream.cpp
	Core/ZstdStream.cpp
	Core/Maths/EulerAng.cpp
	Core/Maths/Maths.cpp
	Core/Maths/Matrix.cpp
	Core/Maths/Quaternion.cpp
	Core/Maths/Vector.cpp
	ModelInfo/AtomicModelInfo.cpp
	ModelInfo/BaseModelInfo.cpp
	ModelInfo/ClumpModelInfo.cpp
	ModelInfo/LodAtomicModelInfo.cpp
	ModelInfo/CustomModelSlots.cpp
	ModelInfo/ModelCheck.cpp
	ModelInfo/ModelInfo.cpp
	ModelInfo/PedModelInfo.cpp
	ModelInfo/VehicleModelInfo.cpp
	ModelInfo/WeaponModelInfo.cpp
	ModelInfo/ModelUtil.cpp
	World/Objects/BreakObject.cpp
	Scripts/Native/CarMod.cpp
	World/Objects/DummyObject.cpp
	World/Objects/Object.cpp
	World/Objects/ObjectData.cpp
	World/Objects/Projectile.cpp
	Peds/CivilianPed.cpp
	Peds/Ped.cpp
	Peds/PedFight.cpp
	Peds/PedGeometryAnalyser.cpp
	Peds/IK/PedIK.cpp
	Peds/PedIntelligence.cpp
	Peds/PedPlacement.cpp
	Peds/PedParachute.cpp
	Peds/PedTaskRecord.cpp
	Peds/PlayerPed.cpp
	Peds/PlayerSlots.cpp
	Peds/PedActions.cpp
	Peds/PedActors.cpp
	Renderer/Pipes/CarFXRenderer.cpp
	Renderer/Pipes/CustomBuildingRenderer.cpp
	Renderer/Pipes/CustomBuildingDNPipeline.cpp
	Renderer/Pipes/CustomBuildingPipeline.cpp
	Renderer/Pipes/CustomCarEnvMapPipeline.cpp
	Renderer/Pipes/CustomPipelinesCommon.cpp
	Renderer/Pipes/PC_GrassRenderer.cpp
	World/Plants/PC_PlantsMgr.cpp
	World/Plants/PC_PlantsMgr_overlay.cpp
	Peds/IK/BoneNode.cpp
	Peds/IK/IKChain.cpp
	World/2dEffect.cpp
	World/Birds.cpp
	World/Scene/Clouds.cpp
	World/Scene/Coronas.cpp
	World/Scene/CustomCarPlateMgr.cpp
	World/Scene/DebugDraw.cpp
	Renderer/CustomRoadsignMgr.cpp
	Renderer/Draw.cpp
	World/Fluff.cpp
	Renderer/Font.cpp
	World/Glass.cpp
	World/Scene/Frame.cpp
	World/Scene/GpuScene.cpp
	Renderer/Gamma.cpp
	Renderer/MBlur.cpp
	World/Scene/Occlusion.cpp
	World/Scene/PointLights.cpp
	World/Scene/PostEffects.cpp
	World/Scene/CloudLayer.cpp
	World/Scene/RealSkybox.cpp
	World/Scene/RealTimeShadow.cpp
	World/Scene/RtShadows.cpp
	World/Scene/Shadows.cpp
	Renderer/Sprite.cpp
	Renderer/Sprite2d.cpp
	World/Scene/StencilShadows.cpp
	World/Streaming/Streaming.cpp
	World/Streaming/StreamingThread.cpp
	World/Weather/Weather.cpp
	World/Weather/WindModifiers.cpp
	World/Scene/WorldScan.cpp
	World/ZoneCull.cpp
	World/Streaming/StreamingUtil.cpp
	Renderer/RwStuff/Handy.cpp
	Renderer/RwStuff/Lights.cpp
	Core/MemoryMgr.cpp
	Renderer/RwStuff/NodeNamePlugin.cpp
	Renderer/RwStuff/PipelinePlugin.cpp
	Renderer/RwStuff/RwCam.cpp
	App/RwPlugins.cpp
	Renderer/RwStuff/TexDb.cpp
	Renderer/RwStuff/TxdLoad.cpp
	Renderer/RwStuff/TxdStore.cpp
	World/Scene/VisibilityPlugins.cpp
	Renderer/RwStuff/WindPlugin.cpp
	Peds/Tasks/Task.cpp
	Peds/Tasks/TaskAnims.cpp
	Peds/Tasks/TaskAttack.cpp
	Peds/Tasks/TaskBasic.cpp
	Peds/Tasks/TaskCar.cpp
	Peds/Tasks/TaskCarAccessories.cpp
	Peds/Tasks/TaskCarUtils.cpp
	Peds/Tasks/TaskCollisionResponse.cpp
	Peds/Tasks/TaskGoTo.cpp
	Peds/Tasks/TaskJumpFall.cpp
	Peds/Tasks/TaskManager.cpp
	Peds/Tasks/TaskPlayer.cpp
	Peds/Tasks/TaskSecondary.cpp
	FrontEnd/Messages.cpp
	FrontEnd/Text.cpp
	Core/Charset.cpp
	Core/CpuInfo.cpp
	Vehicles/Automobile.cpp
	Vehicles/Bike.cpp
	Vehicles/Bmx.cpp
	Vehicles/Boat.cpp
	Vehicles/DamageMgr.cpp
	Vehicles/Door.cpp
	Vehicles/Floater.cpp
	Vehicles/HandlingMgr.cpp
	Vehicles/Heli.cpp
	Vehicles/MonsterTruck.cpp
	Vehicles/Planes.cpp
	Vehicles/QuadBike.cpp
	Vehicles/Trailer.cpp
	Vehicles/Train.cpp
	Vehicles/Transmission.cpp
	Vehicles/Vehicle.cpp
	Vehicles/VehicleAnimGroupData.cpp
	World/Water/WaterCreatures.cpp
	World/Water/WaterLevel.cpp
	Vehicles/VehicleScript.cpp
	World/Plants/PlantSurfPropMgr.cpp
	Weapons/BulletInfo.cpp
	Weapons/Explosion.cpp
	Weapons/ProjectileInfo.cpp
	Weapons/ShotInfo.cpp
	Weapons/Weapon.cpp
	Weapons/WeaponEffects.cpp
	Weapons/WeaponInfo.cpp
	App/main.cpp
	App/StartupLog.cpp
	App/Window.cpp
	App/Input/Binds.cpp
	App/Input/Input.cpp
	App/Events.cpp
	App/Input/Keyboard.cpp
	Peds/Input/PadState.cpp
	App/Skeleton.cpp
	Scripts/ScriptConsole.cpp
	Scripts/CustomScript.cpp
	Scripts/ScriptMemory.cpp
	Audio/ScriptAudioStream.cpp
	GUI/Labels/ChatBubble.cpp
	GUI/Windows/ChatWindow.cpp
	GUI/Windows/DownloadWindow.cpp
	GUI/Windows/CmdProcs.cpp
	GUI/ClientConfig.cpp
	GUI/Windows/CmdWindow.cpp
	GUI/Windows/DeathWindow.cpp
	GUI/Windows/Dialog.cpp
	GUI/DXUT/DXUTGui.cpp
	GUI/DXUT/DXUTIME.cpp
	GUI/DXUT/FontFace.cpp
	GUI/DXUT/FontRender.cpp
	GUI/Menu/GraphicsMenu.cpp
	GUI/Gui.cpp
	GUI/Menu/ImGuiMenu.cpp
	GUI/Windows/ConsoleWindow.cpp
	GUI/Windows/DebugOverlay.cpp
	GUI/DXUT/GuiBase.cpp
	GUI/Windows/HelpDialog.cpp
	GUI/Labels/Label.cpp
	GUI/Windows/NetStats.cpp
	World/Objects/ObjectMaterialText.cpp
	World/Objects/ObjectScript.cpp
	GUI/Labels/PlayerTags.cpp
	GUI/Windows/ScoreBoard.cpp
	GUI/Screenshot.cpp
	GUI/Windows/SpawnScreen.cpp
	GUI/TextDraw/TextDraw.cpp
	GUI/TextDraw/ModelPreview.cpp
	GUI/TextDraw/TextDrawSelection.cpp
	GUI/ObjectEdit.cpp
)

if(WIN32)
	target_sources(gta_sa PRIVATE App/gta_sa.rc App/DeviceDialog.cpp $<$<BOOL:${MSVC}>:Core/Platform/CrashWindow.cpp> Core/Platform/windows.cpp)
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
	target_sources(gta_sa PRIVATE Core/Platform/posix.cpp Core/Platform/linux.cpp)
elseif(APPLE)
	target_sources(gta_sa PRIVATE Core/Platform/posix.cpp Core/Platform/macos.cpp)
else()
	message(FATAL_ERROR "no platform layer for ${CMAKE_SYSTEM_NAME}")
endif()
# the system's headers have names of the game's
set_source_files_properties(Core/Platform/windows.cpp Core/Platform/posix.cpp Core/Platform/linux.cpp Core/Platform/macos.cpp
	PROPERTIES SKIP_PRECOMPILE_HEADERS ON)
# Core/Maths/SIMD.h's functions inlined in a debug build too
if(MSVC)
	set_source_files_properties(Core/Maths/Matrix.cpp Core/Maths/Vector.cpp Collision/Collision.cpp Renderer/Pipes/CustomBuildingDNPipeline.cpp
		PROPERTIES COMPILE_OPTIONS "$<$<CONFIG:Debug>:/Ob1>")
endif()

# the commit, branch and day of the build for the console's start, looked at on each build
find_package(Git QUIET)
set(BUILD_INFO_HEADER ${CMAKE_CURRENT_BINARY_DIR}/generated/buildinfo.h)
add_custom_target(gta_sa_buildinfo
	COMMAND ${CMAKE_COMMAND} -DGIT_EXECUTABLE=${GIT_EXECUTABLE} -DSOURCE_DIR=${CMAKE_SOURCE_DIR} -DOUTPUT=${BUILD_INFO_HEADER}
		-P ${CMAKE_CURRENT_SOURCE_DIR}/buildinfo.cmake
	BYPRODUCTS ${BUILD_INFO_HEADER}
	VERBATIM)
add_dependencies(gta_sa gta_sa_buildinfo)
target_include_directories(gta_sa PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/generated)

set_target_properties(gta_sa PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_precompile_headers(gta_sa PRIVATE $<$<COMPILE_LANGUAGE:CXX>:${GTA_SRC_DIR}/stdafx.h>)
# these don't know the game: base.h in place of the precompiled header, that has the game in it
get_target_property(BASE_SOURCES gta_sa SOURCES)
list(FILTER BASE_SOURCES INCLUDE REGEX "^(Core|Network/Transport|Renderer)/.*\\.cpp$")
list(FILTER BASE_SOURCES EXCLUDE REGEX "^Core/Platform/")
set_source_files_properties(${BASE_SOURCES} PROPERTIES SKIP_PRECOMPILE_HEADERS ON)
set_property(SOURCE ${BASE_SOURCES} APPEND PROPERTY COMPILE_OPTIONS "$<IF:$<CXX_COMPILER_ID:MSVC>,/FIbase.h,-includebase.h>")

target_include_directories(gta_sa PRIVATE
	${GTA_SRC_DIR}
	${CMAKE_SOURCE_DIR}/include
	${THIRDPARTY_DIR}
	${THIRDPARTY_DIR}/dr_libs)
target_compile_definitions(gta_sa PRIVATE $<UPPER_CASE:$<CONFIG>>_BUILD)
# the hash alone, without its file and text helpers
target_compile_definitions(gta_sa PRIVATE SHA1_NO_UTILITY_FUNCTIONS SHA1_NO_STL_FUNCTIONS)
# a printf whose arguments don't fit its text doesn't compile
if(MSVC)
	target_compile_options(gta_sa PRIVATE /we4473 /we4474 /we4477)
else()
	target_compile_options(gta_sa PRIVATE -Werror=format -Wno-format-zero-length)
	# a text longer than its buffer is just cut, only gcc checks it with the rest
	if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
		target_compile_options(gta_sa PRIVATE -Wno-format-truncation -Wno-error=format-overflow)
	endif()
endif()
target_link_libraries(gta_sa PRIVATE librw RakNet::RakNet SDL3::SDL3 CURL::libcurl Freetype::Freetype Vorbis::vorbisfile OpenAL::OpenAL Tracy::TracyClient imgui zstd lzma)

if(WIN32)
	target_compile_definitions(gta_sa PRIVATE WIN32 _WINDOWS _WINSOCKAPI_)
	target_link_libraries(gta_sa PRIVATE iconv winmm ws2_32 crypt32 secur32 bcrypt iphlpapi imm32 setupapi version cfgmgr32 psapi comctl32 dbghelp $<$<BOOL:${MSVC}>:BugTrap>)
	if(MSVC)
		target_compile_options(gta_sa PRIVATE ${GTA_MSVC_WARNINGS})
		# the symbols' name alone goes into the binary, not the path it was built at
		target_link_options(gta_sa PRIVATE /PDBALTPATH:$<TARGET_PDB_FILE_NAME:gta_sa>)
		# silentpatch's: the device dialog with the system's visual styles, common controls 6
		target_link_options(gta_sa PRIVATE "/MANIFESTDEPENDENCY:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'")
	endif()
	set_target_properties(gta_sa PROPERTIES
		VS_DEBUGGER_WORKING_DIRECTORY "${GTA_GAME_DIR}"
		VS_DEBUGGER_COMMAND_ARGUMENTS "${GTA_DEBUG_ARGS}")
elseif(APPLE)
	target_link_libraries(gta_sa PRIVATE Iconv::Iconv "-framework CoreFoundation" "-framework CoreServices")
else()
	find_package(Threads REQUIRED)
	target_compile_definitions(gta_sa PRIVATE HAVE_FONTCONFIG)
	target_link_libraries(gta_sa PRIVATE Fontconfig::Fontconfig Threads::Threads ${CMAKE_DL_LIBS})
endif()
