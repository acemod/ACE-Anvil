//------------------------------------------------------------------------------------------------
modded class SCR_CharacterControllerComponent
{
	protected IEntity m_ACE_Throwing_Cooked;
	protected EventHandlerManagerComponent m_ACE_Throwing_Events;

	//------------------------------------------------------------------------------------------------
	//! The character is replicated to observers as well as the player holding the grenade.
	void ACE_Throwing_PlayCook(IEntity grenade)
	{
		if (!Replication.IsServer())
			return;

		RplComponent replica = RplComponent.Cast(grenade.FindComponent(RplComponent));
		if (replica)
			Rpc(RpcDo_ACE_Throwing_PlayCook, replica.Id());

		if (!System.IsConsoleApp())
			ACE_Throwing_PlayLever(grenade);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Broadcast)]
	protected void RpcDo_ACE_Throwing_PlayCook(RplId id)
	{
		RplComponent replica = RplComponent.Cast(Replication.FindItem(id));
		if (replica)
			ACE_Throwing_PlayLever(replica.GetEntity());
	}

	//------------------------------------------------------------------------------------------------
	protected void ACE_Throwing_PlayLever(IEntity grenade)
	{
		if (!grenade || grenade == m_ACE_Throwing_Cooked || grenade.GetRootParent() != GetOwner())
			return;

		SoundComponent sound = SoundComponent.Cast(grenade.FindComponent(SoundComponent));
		if (!sound || sound.GetEventIndex("SOUND_THROWN") < 0)
		{
			// Timed grenades without a lever event still need an audible cue.
			vector transform[4];
			grenade.GetWorldTransform(transform);
			AudioSystem.PlayEvent("{AC072A5AAF5C6923}Sounds/Weapons/Grenades/M67/Weapons_M67_Fuze.acp", "SOUND_THROWN", transform);
			return;
		}

		AudioHandle handle = sound.SoundEvent("SOUND_THROWN");
		if (!sound.IsHandleValid(handle))
			return;

		m_ACE_Throwing_Cooked = grenade;
		if (m_ACE_Throwing_Events)
			return;

		m_ACE_Throwing_Events = EventHandlerManagerComponent.Cast(GetOwner().FindComponent(EventHandlerManagerComponent));
		if (m_ACE_Throwing_Events)
			m_ACE_Throwing_Events.RegisterScriptHandler("OnGrenadeThrown", this, ACE_Throwing_OnThrown);
	}

	//------------------------------------------------------------------------------------------------
	//! Native release starts SOUND_THROWN immediately before this event.
	protected void ACE_Throwing_OnThrown(int playerId, BaseWeaponComponent weapon, IEntity grenade)
	{
		if (grenade && grenade == m_ACE_Throwing_Cooked)
		{
			SoundComponent sound = SoundComponent.Cast(grenade.FindComponent(SoundComponent));
			if (sound)
				sound.TerminateAll();
		}

		m_ACE_Throwing_Cooked = null;
		m_ACE_Throwing_Events.RemoveScriptHandler("OnGrenadeThrown", this, ACE_Throwing_OnThrown);
		m_ACE_Throwing_Events = null;
	}

	//------------------------------------------------------------------------------------------------
	//! Stock R cancels a throw. Suppress overlapping stock bindings only during local grenade input.
	override void OnPrepareControls(IEntity owner, ActionManager am, float dt, bool player)
	{
		PlayerController localPlayer = GetGame().GetPlayerController();
		if (player && localPlayer && localPlayer.GetControlledEntity() == owner && am.IsContextActive("ACE_Throwing_GrenadeContext"))
		{
			if (am.GetActionTriggered("ACE_Throwing_Arc"))
				am.SetActionValue("CharacterWeaponADS", 0);

			if (am.IsContextActive("ACE_Throwing_AimContext"))
			{
				if (am.IsContextActive("ACE_Throwing_CookContext") && am.GetActionTriggered("ACE_Throwing_Cook"))
				{
					am.SetActionValue("CharacterCancelThrow", 0);
					am.SetActionValue("CharacterReload", 0);
				}

				if (am.GetActionValue("ACE_Throwing_Power") != 0)
					am.SetActionValue("CharacterSpeedAnalog", 0);
			}
		}

		super.OnPrepareControls(owner, am, dt, player);
	}
}
