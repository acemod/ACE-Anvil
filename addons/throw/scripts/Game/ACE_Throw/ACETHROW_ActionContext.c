// The stock SCR_InfoDisplay owns placement, binding glyphs, visibility and input context checks.
[BaseContainerProps()]
class ACETHROW_ActionContext : SCR_AvailableActionContext
{
	override bool IsAvailable(notnull SCR_AvailableActionsConditionData data, float timeSlice)
	{
		SCR_PlayerController player = SCR_PlayerController.Cast(GetGame().GetPlayerController());
		return player && player.ACETHROW_CanShow(m_sAction);
	}

	//------------------------------------------------------------------------------------------------
	override string GetUIName()
	{
		SCR_PlayerController player = SCR_PlayerController.Cast(GetGame().GetPlayerController());
		if (player)
		{
			string label = player.ACETHROW_Label(m_sAction);
			if (!label.IsEmpty())
				return label;
		}

		return super.GetUIName();
	}
}
