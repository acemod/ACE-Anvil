//------------------------------------------------------------------------------------------------
modded class SCR_CharacterControllerComponent
{
	//------------------------------------------------------------------------------------------------
	//! Stock R cancels a throw. Suppress overlapping stock bindings only during local grenade input.
	override void OnPrepareControls(IEntity owner, ActionManager am, float dt, bool player)
	{
		PlayerController localPlayer = GetGame().GetPlayerController();
		if (player && localPlayer && localPlayer.GetControlledEntity() == owner && am.IsContextActive("ACE_Throw_GrenadeContext"))
		{
			if (am.GetActionTriggered("ACE_Throw_Arc"))
				am.SetActionValue("CharacterWeaponADS", 0);

			if (am.IsContextActive("ACE_Throw_AimContext"))
			{
				if (am.IsContextActive("ACE_Throw_CookContext") && am.GetActionTriggered("ACE_Throw_Cook"))
				{
					am.SetActionValue("CharacterCancelThrow", 0);
					am.SetActionValue("CharacterReload", 0);
				}

				if (am.GetActionValue("ACE_Throw_Power") != 0)
					am.SetActionValue("CharacterSpeedAnalog", 0);
			}
		}

		super.OnPrepareControls(owner, am, dt, player);
	}
}
