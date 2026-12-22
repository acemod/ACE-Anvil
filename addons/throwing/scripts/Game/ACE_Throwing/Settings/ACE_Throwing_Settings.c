//------------------------------------------------------------------------------------------------
[BaseContainerProps()]
class ACE_Throwing_Settings : ACE_ModSettings
{
	[Attribute("1", UIWidgets.CheckBox, "Draw the predicted flight path.", category: "Preview")]
	bool m_bShowTrajectory = true;

	[Attribute("1", UIWidgets.CheckBox, "Mark first contact, even when the line is hidden.", category: "Preview")]
	bool m_bShowLandingDot = true;

	[Attribute("0", UIWidgets.CheckBox, "Override the line and dot settings with a guide that fades over its final 20% and never shows a landing dot.", category: "Preview")]
	bool m_bShortGuide;

	[Attribute("15", UIWidgets.Slider, "Maximum short guide distance along the arc in metres.", "1 100 1", category: "Preview")]
	float m_fShortGuideDistance = 15;

	[Attribute("2", UIWidgets.Slider, "Line thickness in pixels.", "1 8 0.5", category: "Preview")]
	float m_fLineThickness = 2;

	[Attribute("0.11", UIWidgets.Slider, "First contact marker radius in metres.", "0.02 0.5 0.01", category: "Preview")]
	float m_fDotRadius = 0.11;

	[Attribute("0.960785 0.960785 0.960785 0.5", UIWidgets.ColorPicker, "Line and dot colour.", category: "Preview")]
	ref Color m_PreviewColor;

	[Attribute("1 0.22 0 1", UIWidgets.ColorPicker, "Line and dot colour while the fuse is burning.", category: "Preview")]
	ref Color m_LiveColor;

	[Attribute("5", UIWidgets.Slider, "Number of power levels for both styles.", "2 20 1", category: "Power")]
	int m_iPowerLevels = 5;

	[Attribute("5", UIWidgets.Slider, "Starting level for overhand throws. Limited to the configured number of levels.", "1 20 1", category: "Power")]
	int m_iOverhandPower = 5;

	[Attribute("3", UIWidgets.Slider, "Starting level for underhand throws. Limited to the configured number of levels.", "1 20 1", category: "Power")]
	int m_iUnderhandPower = 3;

	[Attribute("15", UIWidgets.Slider, "Launch speed at level one as a percentage of full speed.", "10 100 1", category: "Power")]
	int m_iMinSpeedPercent = 15;

	[Attribute("100", UIWidgets.Slider, "Launch speed at the highest level as a percentage of full speed.", "10 100 1", category: "Power")]
	int m_iMaxSpeedPercent = 100;

	[Attribute("0", UIWidgets.CheckBox, "Start in underhand mode. Prone always uses overhand.", category: "Throwing")]
	bool m_bStartUnderhand;

	[Attribute("5", UIWidgets.Slider, "Degrees below aim for the underhand arc.", "0 30 1", category: "Throwing")]
	float m_fUnderhandDrop = 5;

	[Attribute("20", UIWidgets.Slider, "Extra underhand loft near level aim in degrees. Reduces speed to preserve range.", "0 30 1", category: "Throwing")]
	float m_fUnderhandLoft = 20;

	[Attribute("1", UIWidgets.CheckBox, "Allow players to start the fuse on a held timed grenade.", category: "Throwing")]
	bool m_bAllowCooking = true;

	//------------------------------------------------------------------------------------------------
	static ACE_Throwing_Settings Load()
	{
		BaseGameMode mode = GetGame().GetGameMode();
		if (mode)
		{
			ACE_Throwing_SettingsComponent component = ACE_Throwing_SettingsComponent.Cast(mode.FindComponent(ACE_Throwing_SettingsComponent));
			if (component && component.m_Settings)
				return component.m_Settings;
		}

		ACE_Throwing_Settings settings = ACE_SettingsHelperT<ACE_Throwing_Settings>.GetModSettings();
		if (settings)
			return settings;

		// ACE Core initializes the registry on the server. Clients read the same defaults locally.
		ACE_SettingsConfig config = SCR_ConfigHelperT<ACE_SettingsConfig>.GetConfigObject("{A305FEB7400A2965}Configs/ACE/Settings.conf");
		if (config)
			settings = ACE_Throwing_Settings.Cast(config.GetModSettings(ACE_Throwing_Settings));

		if (settings)
			return settings;

		return new ACE_Throwing_Settings();
	}

	//------------------------------------------------------------------------------------------------
	override void Init()
	{
		m_iPowerLevels = Math.ClampInt(m_iPowerLevels, 2, 20);
		m_iOverhandPower = Math.ClampInt(m_iOverhandPower, 1, m_iPowerLevels);
		m_iUnderhandPower = Math.ClampInt(m_iUnderhandPower, 1, m_iPowerLevels);
		m_iMaxSpeedPercent = Math.ClampInt(m_iMaxSpeedPercent, 10, 100);
		m_iMinSpeedPercent = Math.ClampInt(m_iMinSpeedPercent, 10, m_iMaxSpeedPercent);
		m_fShortGuideDistance = Math.Clamp(m_fShortGuideDistance, 1, 100);
		m_fLineThickness = Math.Clamp(m_fLineThickness, 1, 8);
		m_fDotRadius = Math.Clamp(m_fDotRadius, 0.02, 0.5);
		m_fUnderhandDrop = Math.Clamp(m_fUnderhandDrop, 0, 30);
		m_fUnderhandLoft = Math.Clamp(m_fUnderhandLoft, 0, 30);
		if (!m_PreviewColor)
			m_PreviewColor = Color.FromInt(0x80F5F5F5);
		if (!m_LiveColor)
			m_LiveColor = Color.FromInt(0xFFFF3800);
	}

	//------------------------------------------------------------------------------------------------
	float Scale(int power)
	{
		float fraction = (Math.ClampInt(power, 1, m_iPowerLevels) - 1.0) / (m_iPowerLevels - 1);
		return Math.Lerp(m_iMinSpeedPercent, m_iMaxSpeedPercent, fraction) * 0.01;
	}
}

[ComponentEditorProps(category: "GameScripted/GameMode/Components", description: "Override Ace Throwing defaults for this scenario.")]
class ACE_Throwing_SettingsComponentClass : SCR_BaseGameModeComponentClass
{
}

class ACE_Throwing_SettingsComponent : SCR_BaseGameModeComponent
{
	[Attribute("", UIWidgets.Object, "Use this scenario's throw settings instead of Configs/ACE/Settings.conf.", category: "Ace Throwing")]
	ref ACE_Throwing_Settings m_Settings;
}
