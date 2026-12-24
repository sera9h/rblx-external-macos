/*
----------------------------------------------------------------------------------------------------
___________________________________________
     ⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠒⣦⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀      =========================================================
     ⠀⠀⠀⠀⠀⢠⠶⠚⠛⠲⠦⣤⣀⡤⠏⣧⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀      =========================================================
     ⠀⠀⠀⠀⠀⢸⡀⠀⠀⠀⠀⣀⣀⣀⣠⠟⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀      =======   EXTERNAL OFFSETS DUMPER FOR MAC BY: @yeenrux <3
     ⠀⠀⢀⡴⠒⢦⡉⢲⣦⡀⢠⠟⠀⠀⠀⠀⠀⠀⣠⣶⡆⠀⠀⠀⢀⠀⠀⠀      =========================================================
     ⠀⣰⠋⠀⠀⠀⢹⠊⢠⠔⠛⢢⡀⠀⠀⠀⢠⣾⣿⣿⣿⠀⢀⣴⣿⣆⠀⠀      =========================================================
     ⠀⢿⠀⠀⠀⠀⠸⡀⠈⢤⠤⠼⠁⠀⠀⣰⣿⣿⣿⣿⣿⠀⣾⣿⣿⣿⡀⠀      =========================================================
     ⠀⠈⠣⣀⡀⠀⠀⠀⠀⠀⣆⠀⣀⣠⣴⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⡇⠀      =======
     ⠀⠀⠀⣳⠀⠀⠀⡴⠞⢲⡗⠀⠈⣻⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⡇⠀      =======   version-946bb971ab374656 (ARM64)
     ⢰⠳⠚⠁⠊⢰⠛⠣⠀⠘⠀⠐⠛⠛⠻⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣧⡀      =======
     ⢸⠀⠀⠀⠀⠘⠦⢼⡆⠀⠀⠀⠀⣀⣠⣜⢿⣿⣿⣿⣿⣶⣿⣿⣿⣿⣧⠀      =======   Total Dumped Offsets: 190
     ⠈⠳⠤⢴⠀⡴⠤⠞⣀⡤⠐⠀⠉⠀⠀⣸⠖⢩⣾⣶⣿⣿⣿⣷⠈⠁⠈⠁      =======   Dumped At: 14:56 12/24/26 (CET)
     ⠀⠀⠀⠈⠳⣇⣴⣾⣧⢄⠀⠀⢀⡠⠈⠁⠀⣾⢻⣿⣿⣿⣿⣿⡇⠀⠀⠀      =======   Dumped in: 22.68s
     ⠀⠀⠀⠀⠀⠀⠳⣿⣿⣷⣀⠄⠈⠀⠀⠀⠘⠁⠸⣿⣿⣿⣿⡏⠃⠀⠀⠀      =======
     ⠀⠀⠀⠀⠀⠀⠀⠙⠿⠝⠁⠀⠀⠀⠀⠀⠀⠀⠀⠋⠉⠙⢿⡧⠀⠀⠀⠀      =========================================================
     ⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠃⠀⠀⠀⠀      =========================================================
‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾
----------------------------------------------------------------------------------------------------
https://discord.gg/urJGFzdA3s
*/

// roblox-app-version: 0.751.0.7511587

#pragma once

#include <array>
#include <cstdint>

namespace Offsets {

    namespace Atmosphere {
        inline constexpr uintptr_t Density = 0xb8;
        inline constexpr uintptr_t Glare = 0xbc;
        inline constexpr uintptr_t Haze = 0xc0;
        inline constexpr uintptr_t Offset = 0xc4;
    }

    namespace BasePart {
        inline constexpr uintptr_t ClusterNode = 0x0;
        inline constexpr uintptr_t Color = 0x114;
        inline constexpr uintptr_t LocalTransparencyModifier = 0xe8;
        inline constexpr uintptr_t Primitive = 0x168;
        inline constexpr uintptr_t ReadableTransparency = 0x110;
    }

    namespace Camera {
        inline constexpr uintptr_t CFrame = 0xb8;
        inline constexpr uintptr_t CameraSubject = 0xa8;
        inline constexpr uintptr_t CameraType = 0x118;
        inline constexpr uintptr_t FieldOfView = 0x120;
        inline constexpr uintptr_t Viewport = 0x2a4;
        inline constexpr uintptr_t ViewportSize = 0x2bc;
    }

    namespace DataModel {
        inline constexpr uintptr_t CreatorId = 0x370;
        inline constexpr uintptr_t GameId = 0x378;
        inline constexpr uintptr_t GameLoaded = 0x618;
        inline constexpr uintptr_t HasWriteLock = 0x37917a0;
        inline constexpr uintptr_t InstanceOffset = 0x1f0;
        inline constexpr uintptr_t JobId = 0x2f8;
        inline constexpr uintptr_t PlaceId = 0x380;
        inline constexpr uintptr_t PlaceVersion = 0x39c;
        inline constexpr uintptr_t PrimitiveCount = 0x5f8;
        inline constexpr uintptr_t ServerIP = 0x768;
        inline constexpr uintptr_t SubmitTask = 0x3790b6c;
        inline constexpr uintptr_t ToRenderView1 = 0x1c0;
        inline constexpr uintptr_t ToRenderView2 = 0x8;
        inline constexpr uintptr_t ToRenderView3 = 0x28;
        inline constexpr uintptr_t Workspace = 0x340;
    }

    namespace FakeDataModel {
        inline constexpr uintptr_t Pointer = 0x75b7d18;
        inline constexpr intptr_t RealDataModel = 0x1f8;
    }

    namespace FastCluster {
        inline constexpr uintptr_t MeshEntityVTableRva = 0x0;
        inline constexpr uintptr_t OcclusionFlag = 0x0;
        inline constexpr uintptr_t VTableRva = 0x0;
        inline constexpr uintptr_t VTableRvaSub = 0x0;
    }

    namespace FastClusterBinding {
        inline constexpr uintptr_t Owner = 0x0;
        inline constexpr uintptr_t VTableRva = 0x0;
    }

    namespace FastClusterEntity {
        inline constexpr uintptr_t AlphaByte = 0x0;
        inline constexpr uintptr_t RenderEntityVTableRva = 0x0;
        inline constexpr uintptr_t RenderQueueId = 0x0;
        inline constexpr uintptr_t TechniqueArrayPtr = 0x0;
        inline constexpr uintptr_t VTableRva = 0x0;
    }

    namespace FastFlags {
        inline constexpr uintptr_t PhysicsSenderMaxBandwidthBps = 0x6e9c5b8;
        inline constexpr uintptr_t S2PhysicsSenderRate = 0x6e0ee90;
    }

    namespace FriendService {
        inline constexpr uintptr_t Count = 0x1f8;
        inline constexpr uintptr_t Entries = 0x1f0;
    }

    namespace GuiService {
        inline constexpr uintptr_t MenuIsOpen = 0x135;
    }

    namespace Humanoid {
        inline constexpr uintptr_t AutoJumpEnabled = 0x1bc;
        inline constexpr uintptr_t AutoRotate = 0x1bd;
        inline constexpr uintptr_t AutomaticScalingEnabled = 0x1be;
        inline constexpr uintptr_t BreakJointsOnDeath = 0x1c0;
        inline constexpr uintptr_t CameraOffset = 0x100;
        inline constexpr uintptr_t DisplayDistanceType = 0x164;
        inline constexpr uintptr_t DisplayName = 0xa0;
        inline constexpr uintptr_t EvaluateStateMachine = 0x1c1;
        inline constexpr uintptr_t FloorMaterial = 0x168;
        inline constexpr uintptr_t Health = 0x174;
        inline constexpr uintptr_t HealthDisplayDistance = 0x16c;
        inline constexpr uintptr_t HealthDisplayType = 0x170;
        inline constexpr uintptr_t HipHeight = 0x178;
        inline constexpr uintptr_t Jump = 0x1c4;
        inline constexpr uintptr_t JumpHeight = 0x188;
        inline constexpr uintptr_t JumpPower = 0x18c;
        inline constexpr uintptr_t MaxHealth = 0x190;
        inline constexpr uintptr_t MaxSlopeAngle = 0x194;
        inline constexpr uintptr_t MoveDirection = 0x124;
        inline constexpr uintptr_t MoveToPart = 0xf0;
        inline constexpr uintptr_t MoveToPoint = 0x148;
        inline constexpr uintptr_t NameDisplayDistance = 0x198;
        inline constexpr uintptr_t NameOcclusion = 0x19c;
        inline constexpr uintptr_t PlatformStand = 0x1c5;
        inline constexpr uintptr_t RequiresNeck = 0x1c6;
        inline constexpr uintptr_t RigType = 0x1a8;
        inline constexpr uintptr_t RootPart = 0xd0;
        inline constexpr uintptr_t SeatPart = 0xe0;
        inline constexpr uintptr_t Sit = 0x1c7;
        inline constexpr uintptr_t State = 0x810;
        inline constexpr uintptr_t TargetPoint = 0x130;
        inline constexpr uintptr_t UseJumpPower = 0x1c9;
        inline constexpr uintptr_t Walkspeed = 0x1b8;
        inline constexpr uintptr_t WalkspeedCheck = 0x38c;
    }

    namespace HumanoidState {
        inline constexpr uintptr_t Id = 0x20;
    }

    namespace Instance {
        inline constexpr uintptr_t ChildrenEnd = 0x78;
        inline constexpr uintptr_t ChildrenStart = 0x70;
        inline constexpr uintptr_t ClassDescriptor = 0x18;
        inline constexpr uintptr_t ClassName = 0x8;
        inline constexpr uintptr_t Name = 0x0;
        inline constexpr uintptr_t NameContainer = 0x68;
        inline constexpr uintptr_t Parent = 0x60;
        inline constexpr uintptr_t PropertyMap = 0x208;
        inline constexpr uintptr_t This = 0x8;
    }

    namespace IntValue {
        inline constexpr uintptr_t Value = 0xa0;
    }

    namespace Lighting {
        inline constexpr uintptr_t Ambient = 0xb8;
        inline constexpr uintptr_t Atmosphere = 0x1c8;
        inline constexpr uintptr_t Brightness = 0x104;
        inline constexpr uintptr_t ClockTime = 0xb0;
        inline constexpr uintptr_t ExposureCompensation = 0x110;
        inline constexpr uintptr_t FogEnd = 0x118;
        inline constexpr uintptr_t FogStart = 0x11c;
        inline constexpr uintptr_t GlobalShadows = 0x134;
        inline constexpr uintptr_t GradientBottom = 0x180;
        inline constexpr uintptr_t GradientTop = 0x140;
        inline constexpr uintptr_t LightColor = 0x14c;
        inline constexpr uintptr_t LightDirection = 0x158;
        inline constexpr uintptr_t MoonPosition = 0x174;
        inline constexpr uintptr_t OutdoorAmbient = 0xe8;
        inline constexpr uintptr_t ShadowSoftness = 0x12c;
        inline constexpr uintptr_t Sky = 0x1b8;
        inline constexpr uintptr_t Source = 0x164;
        inline constexpr uintptr_t SunPosition = 0x168;
    }

    namespace LocalScript {
        inline constexpr uintptr_t Bytecode = 0x168;
    }

    namespace LogService {
        inline constexpr uintptr_t Print = 0x26f817c;
    }

    namespace MaterialLayer {
        inline constexpr uintptr_t ColorData = 0x0;
        inline constexpr uintptr_t FillModeByte = 0x0;
        inline constexpr uintptr_t Flags2 = 0x0;
        inline constexpr uintptr_t MatFlags = 0x0;
        inline constexpr uintptr_t Param = 0x0;
        inline constexpr uintptr_t Stride = 0x0;
    }

    namespace Misc {
        inline constexpr uintptr_t StringFlag = 0x17;
        inline constexpr uintptr_t StringLength = 0x8;
    }

    namespace ModuleScript {
        inline constexpr uintptr_t Bytecode = 0x110;
        inline constexpr uintptr_t Context = 0x120;
    }

    namespace ObjectValue {
        inline constexpr uintptr_t Value = 0xa0;
    }

    namespace Player {
        inline constexpr uintptr_t AccountAge = 0x34c;
        inline constexpr uintptr_t CameraMode = 0x360;
        inline constexpr uintptr_t DisplayName = 0x108;
        inline constexpr uintptr_t HealthDisplayDistance = 0x388;
        inline constexpr uintptr_t LocalPlayer = 0x108;
        inline constexpr uintptr_t LocaleId = 0xf0;
        inline constexpr uintptr_t MaxZoomDistance = 0x358;
        inline constexpr uintptr_t MinZoomDistance = 0x35c;
        inline constexpr uintptr_t ModelInstance = 0x288;
        inline constexpr uintptr_t Mouse = 0x1280;
        inline constexpr uintptr_t NameDisplayDistance = 0x398;
        inline constexpr uintptr_t Team = 0x2c8;
        inline constexpr uintptr_t TeamColor = 0x3a4;
        inline constexpr uintptr_t UserId = 0xb8;
    }

    namespace Primitive {
        inline constexpr uintptr_t AssemblyAngularVelocity = 0xec;
        inline constexpr uintptr_t AssemblyLinearVelocity = 0xe0;
        inline constexpr uintptr_t CFrame = 0xb0;
        inline constexpr uintptr_t Flags = 0x1be;
        inline constexpr uintptr_t Position = 0xd4;
        inline constexpr uintptr_t Rotation = 0xb0;
        inline constexpr uintptr_t Size = 0x1c4;
    }

    namespace PrimitiveFlags {
        inline constexpr uintptr_t Anchored = 0x1;
        inline constexpr uintptr_t CanCollide = 0x2;
    }

    namespace Property {
        inline constexpr uintptr_t Name = 0x8;
        inline constexpr uintptr_t Scriptable = 0xb2;
        inline constexpr uintptr_t ScriptableBit = 0x10;
    }

    namespace PropertyMap {
        inline constexpr uintptr_t Entries = 0x20;
        inline constexpr uintptr_t EntrySize = 0x10;
        inline constexpr uintptr_t EntryState = 0x8;
        inline constexpr uintptr_t Mask = 0x8;
    }

    namespace RenderView {
        inline constexpr uintptr_t LightingValid = 0x278;
        inline constexpr uintptr_t VisualEngine = 0x20;
    }

    namespace ScriptContext {
        inline constexpr uintptr_t RequireBypass = 0xad0;
    }

    namespace SharedString {
        inline constexpr uintptr_t Data = 0x18;
        inline constexpr uintptr_t Flag = 0x2f;
        inline constexpr uintptr_t Size = 0x20;
    }

    namespace TaskScheduler {
        inline constexpr uintptr_t JobEnd = 0xd8;
        inline constexpr uintptr_t JobName = 0x18;
        inline constexpr uintptr_t JobStart = 0xd0;
        inline constexpr uintptr_t MaxFPS = 0xb8;
        inline constexpr uintptr_t Pointer = 0x7436c88;
    }

    namespace Team {
        inline constexpr uintptr_t BrickColor = 0xa0;
    }

    namespace TechniqueArray {
        inline constexpr uintptr_t BeginOffset = 0x0;
        inline constexpr uintptr_t EndOffset = 0x0;
    }

    namespace UserInputService {
        inline constexpr uintptr_t WindowInputState = 0x298;
    }

    namespace VisualEngine {
        inline constexpr uintptr_t Dimensions = 0xb40;
        inline constexpr uintptr_t Pointer = 0x714e760;
        inline constexpr uintptr_t RenderView = 0xc80;
        inline constexpr uintptr_t ViewMatrix = 0x1e0;
    }

    namespace WindowInputState {
        inline constexpr uintptr_t CurrentTextBox = 0x30;
    }

    namespace Workspace {
        inline constexpr uintptr_t CurrentCamera = 0x480;
        inline constexpr uintptr_t DistributedGameTime = 0x4a0;
        inline constexpr uintptr_t ReadOnlyGravity = 0x9a8;
        inline constexpr uintptr_t World = 0x3e8;
    }

    namespace World {
        inline constexpr uintptr_t AirProperties = 0x2a8;
        inline constexpr uintptr_t FallenPartsDestroyHeight = 0x284;
        inline constexpr uintptr_t Gravity = 0x290;
        inline constexpr uintptr_t Primitives = 0x2f8;
        inline constexpr uintptr_t worldStepsPerSec = 0x890;
    }

    namespace WorldRoot {
        inline constexpr uintptr_t FindPartOnRayWithIgnoreListBoundDesc = 0x72c1f28;
        inline constexpr uintptr_t FindPartOnRayWithIgnoreListFn = 0x7c14a8;
        inline constexpr uintptr_t FindPartOnRayWithWhitelistBoundDesc = 0x72c2000;
        inline constexpr uintptr_t FindPartOnRayWithWhitelistFn = 0x7c1534;
        inline constexpr uintptr_t FunctionPointerOffset = 0xa8;
        inline constexpr uintptr_t RaycastBoundDesc = 0x72c1350;
        inline constexpr uintptr_t RaycastFn = 0x7c7220;
    }

    namespace Alloc { // not found by the dumper on this version (remote spy disabled)
        inline constexpr uintptr_t Deallocate = 0x0;
    }
    namespace Reflection { // not found by the dumper on this version (remote spy disabled)
        inline constexpr uintptr_t TextEnd = 0x0;
        inline constexpr uintptr_t TextStart = 0x0;
        inline constexpr uintptr_t ToStringMember = 0x0;
    }
    namespace RemoteEvents { // not found by the dumper on this version (remote spy disabled)
        inline constexpr uintptr_t OnClientEvent = 0x0;
        inline constexpr uintptr_t OnInvokeClient = 0x0;
        inline constexpr uintptr_t OnInvokeError = 0x0;
        inline constexpr uintptr_t OnInvokeSuccess = 0x0;
        inline constexpr uintptr_t UnreliableOnClientEvent = 0x0;
    }
    namespace RemoteMethods { // not found by the dumper on this version (remote spy disabled)
        inline constexpr uintptr_t EventDispatch = 0x0;
        inline constexpr uintptr_t EventFireServer = 0x0;
        inline constexpr uintptr_t FunctionDispatch = 0x0;
        inline constexpr uintptr_t InvokeServer = 0x0;
        inline constexpr uintptr_t UnreliableDispatch = 0x0;
        inline constexpr uintptr_t UnreliableFireServer = 0x0;
    }
    namespace RemoteSlots { // not found by the dumper on this version (remote spy disabled)
        inline constexpr uintptr_t EventDispatch = 0x0;
        inline constexpr uintptr_t EventFire = 0x0;
        inline constexpr uintptr_t FunctionDispatch = 0x0;
        inline constexpr uintptr_t InvokeServerDesc = 0x0;
        inline constexpr uintptr_t UnreliableDispatch = 0x0;
        inline constexpr uintptr_t UnreliableFire = 0x0;
    }
    namespace RemoteTypes { // not found by the dumper on this version (remote spy disabled)
        inline constexpr uintptr_t Array = 0x0;
        inline constexpr uintptr_t BinaryString = 0x0;
        inline constexpr uintptr_t Bool = 0x0;
        inline constexpr uintptr_t Buffer = 0x0;
        inline constexpr uintptr_t ContentId = 0x0;
        inline constexpr uintptr_t Dictionary = 0x0;
        inline constexpr uintptr_t Double = 0x0;
        inline constexpr uintptr_t EnumRegistry = 0x0;
        inline constexpr uintptr_t Float = 0x0;
        inline constexpr uintptr_t Instance = 0x0;
        inline constexpr uintptr_t Int32 = 0x0;
        inline constexpr uintptr_t Int64 = 0x0;
        inline constexpr uintptr_t Null = 0x0;
        inline constexpr uintptr_t Object = 0x0;
        inline constexpr uintptr_t String = 0x0;
    }

}
