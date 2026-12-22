//------------------------------------------------------------------------------------------------
// The stock SCR_InfoDisplay owns placement, binding glyphs, visibility and input context checks.
[BaseContainerProps()]
class ACE_Throwing_ActionContext : SCR_AvailableActionContext
{
	override bool IsAvailable(notnull SCR_AvailableActionsConditionData data, float timeSlice)
	{
		SCR_PlayerController player = SCR_PlayerController.Cast(GetGame().GetPlayerController());
		return player && player.ACE_Throwing_CanShow(m_sAction);
	}

	//------------------------------------------------------------------------------------------------
	override string GetUIName()
	{
		SCR_PlayerController player = SCR_PlayerController.Cast(GetGame().GetPlayerController());
		if (player)
		{
			string label = player.ACE_Throwing_Label(m_sAction);
			if (!label.IsEmpty())
				return label;
		}

		return super.GetUIName();
	}
}
