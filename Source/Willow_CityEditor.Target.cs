// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;
using System.Collections.Generic;

public class Willow_CityEditorTarget : TargetRules
{
	public Willow_CityEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.V7;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_8;
		ExtraModuleNames.Add("Willow_City");
		bOverrideBuildEnvironment = true;
		ShadowVariableWarningLevel = WarningLevel.Off;
		// Clang-only Flags; MSVC (cl.exe) lehnt sie ab
		if (Target.Platform != UnrealTargetPlatform.Win64 || WindowsPlatform.Compiler.IsClang())
		{
			AdditionalCompilerArguments = "-Wno-error -Wno-deprecated-literal-operator";
		}
	}
}
