[BaseContainerProps(configRoot: true)]
class ACETHROW_Settings
{
	[Attribute("1", UIWidgets.CheckBox, "Draw the predicted flight path.", category: "Preview")]
	bool m_bShowTrajectory = true;

	[Attribute("1", UIWidgets.CheckBox, "Mark first contact, even when the line is hidden.", category: "Preview")]
	bool m_bShowLandingDot = true;

	[Attribute("2", UIWidgets.Slider, "Line thickness in pixels.", "1 8 0.5", category: "Preview")]
	float m_fLineThickness = 2;

	[Attribute("0.11", UIWidgets.Slider, "First contact marker radius in metres.", "0.02 0.5 0.01", category: "Preview")]
	float m_fDotRadius = 0.11;

	[Attribute("0.960785 0.960785 0.960785 1", UIWidgets.ColorPicker, "Line and dot colour.", category: "Preview")]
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

	[Attribute("0", UIWidgets.CheckBox, "Start in underhand mode. Prone always uses overhand.", category: "Throw")]
	bool m_bStartUnderhand;

	[Attribute("4", UIWidgets.Slider, "Degrees below aim for the underhand arc.", "0 30 1", category: "Throw")]
	float m_fUnderhandDrop = 4;

	[Attribute("1", UIWidgets.CheckBox, "Allow players to start the fuse on a held timed grenade.", category: "Throw")]
	bool m_bAllowCooking = true;

	//------------------------------------------------------------------------------------------------
	static ACETHROW_Settings Load()
	{
		BaseGameMode mode = GetGame().GetGameMode();
		if (mode)
		{
			ACETHROW_SettingsComponent component = ACETHROW_SettingsComponent.Cast(mode.FindComponent(ACETHROW_SettingsComponent));
			if (component && component.m_Settings)
				return component.m_Settings;
		}

		Resource config = BaseContainerTools.LoadContainer("{6B35AD90EA7D3001}Configs/AceThrow.conf");
		if (config && config.IsValid())
		{
			ACETHROW_Settings settings = ACETHROW_Settings.Cast(BaseContainerTools.CreateInstanceFromContainer(config.GetResource().ToBaseContainer()));
			if (settings)
				return settings;
		}

		return new ACETHROW_Settings();
	}

	//------------------------------------------------------------------------------------------------
	void Validate()
	{
		m_iPowerLevels = Math.ClampInt(m_iPowerLevels, 2, 20);
		m_iOverhandPower = Math.ClampInt(m_iOverhandPower, 1, m_iPowerLevels);
		m_iUnderhandPower = Math.ClampInt(m_iUnderhandPower, 1, m_iPowerLevels);
		m_iMaxSpeedPercent = Math.ClampInt(m_iMaxSpeedPercent, 10, 100);
		m_iMinSpeedPercent = Math.ClampInt(m_iMinSpeedPercent, 10, m_iMaxSpeedPercent);
		m_fLineThickness = Math.Clamp(m_fLineThickness, 1, 8);
		m_fDotRadius = Math.Clamp(m_fDotRadius, 0.02, 0.5);
		m_fUnderhandDrop = Math.Clamp(m_fUnderhandDrop, 0, 30);
		if (!m_PreviewColor)
			m_PreviewColor = Color.FromInt(0xFFF5F5F5);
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

[ComponentEditorProps(category: "GameScripted/GameMode/Components", description: "Override Ace Throw defaults for this scenario.")]
class ACETHROW_SettingsComponentClass : SCR_BaseGameModeComponentClass
{
}

class ACETHROW_SettingsComponent : SCR_BaseGameModeComponent
{
	[Attribute("", UIWidgets.Object, "Use this scenario's throw settings instead of Configs/AceThrow.conf.", category: "Ace Throw")]
	ref ACETHROW_Settings m_Settings;
}
