// @limnixz
const basePart = ["Part", "MeshPart", "WedgePart", "CornerWedgePart", "TrussPart", "SpawnLocation", "Seat", "VehicleSeat", "Terrain"];

const groups = {
  BasePart: basePart,
  FormFactorPart: ["Part", "WedgePart", "CornerWedgePart", "SpawnLocation", "Seat"],
  JointInstance: [
    "Weld", "Motor6D", "Motor", "Snap", "Glue", "Rotate", "RotateP", "RotateV",
    "ManualWeld", "ManualGlue", "VelocityMotor", "ManualSurfaceJointInstance",
  ],
  Constraint: [
    "WeldConstraint", "RigidConstraint", "HingeConstraint", "RopeConstraint", "SpringConstraint",
    "BallSocketConstraint", "CylindricalConstraint", "PrismaticConstraint", "RodConstraint",
    "UniversalConstraint", "PlaneConstraint", "TorsionSpringConstraint", "NoCollisionConstraint",
    "AlignPosition", "AlignOrientation", "LinearVelocity", "AngularVelocity", "VectorForce",
    "LineForce", "Torque", "AnimationConstraint",
  ],
  BodyMover: [
    "BodyVelocity", "BodyPosition", "BodyGyro", "BodyForce", "BodyAngularVelocity",
    "BodyThrust", "RocketPropulsion",
  ],
  GuiObject: [
    "Frame", "TextLabel", "TextButton", "ImageLabel", "ImageButton", "TextBox",
    "ScrollingFrame", "ViewportFrame", "CanvasGroup", "VideoFrame",
  ],
  GuiButton: ["TextButton", "ImageButton"],
  LayerCollector: ["ScreenGui", "SurfaceGui", "BillboardGui"],
  UIComponent: [
    "UICorner", "UIStroke", "UIGradient", "UIListLayout", "UIGridLayout", "UIPageLayout",
    "UITableLayout", "UIPadding", "UIScale", "UIFlexItem", "UIAspectRatioConstraint",
    "UISizeConstraint", "UITextSizeConstraint", "UIDragDetector",
  ],
  LuaSourceContainer: ["Script", "LocalScript", "ModuleScript"],
  BaseScript: ["Script", "LocalScript"],
  ValueBase: [
    "IntValue", "NumberValue", "StringValue", "BoolValue", "ObjectValue", "Vector3Value",
    "CFrameValue", "Color3Value", "BrickColorValue", "RayValue", "IntConstrainedValue",
    "DoubleConstrainedValue",
  ],
  Light: ["PointLight", "SpotLight", "SurfaceLight"],
  PostEffect: [
    "BloomEffect", "BlurEffect", "ColorCorrectionEffect", "ColorGradingEffect",
    "DepthOfFieldEffect", "SunRaysEffect", "Atmosphere",
  ],
  SoundEffect: [
    "ReverbSoundEffect", "EchoSoundEffect", "EqualizerSoundEffect", "PitchShiftSoundEffect",
    "ChorusSoundEffect", "CompressorSoundEffect", "DistortionSoundEffect", "FlangeSoundEffect",
    "TremoloSoundEffect",
  ],
  PVInstance: ["Model", "Actor", "WorldModel", "Workspace", "Tool", "HopperBin", ...basePart],
  BackpackItem: ["Tool", "HopperBin"],
  CharacterAppearance: ["Shirt", "Pants", "ShirtGraphic", "BodyColors", "CharacterMesh"],
  Accoutrement: ["Accessory", "Hat"],
};

const groupsByName = new Map(Object.entries(groups).map(([name, classes]) => [name.toLowerCase(), classes]));

const toClassSet = (values) => {
  if (!values.length) return null;
  const set = new Set();
  for (const value of values) {
    const lower = value.toLowerCase();
    const group = groupsByName.get(lower);
    if (group) group.forEach((className) => set.add(className.toLowerCase()));
    else set.add(lower);
  }
  return set;
};

export function parseExplorerQuery(raw) {
  const text = [];
  const isValues = [];
  const hasValues = [];

  for (const token of raw.trim().split(/\s+/).filter(Boolean)) {
    const lower = token.toLowerCase();
    if (lower.startsWith("is:")) {
      if (token.length > 3) isValues.push(token.slice(3));
    } else if (lower.startsWith("has:")) {
      if (token.length > 4) hasValues.push(token.slice(4));
    } else {
      text.push(token);
    }
  }

  const filter = {
    text: text.join(" ").toLowerCase(),
    is: toClassSet(isValues),
    has: toClassSet(hasValues),
  };
  filter.active = Boolean(filter.text || filter.is || filter.has);
  return filter;
}
