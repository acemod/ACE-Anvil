//------------------------------------------------------------------------------------------------
modded class SCR_PlayerController
{
	protected ref ACE_Throw_Settings m_ACE_Throw_Settings;
	protected bool m_bACE_Throw_Underhand;
	protected int m_iACE_Throw_OverhandPower;
	protected int m_iACE_Throw_UnderhandPower;
	protected IEntity m_ACE_Throw_Live;
	protected SoundComponent m_ACE_Throw_CookSound;

	//------------------------------------------------------------------------------------------------
	ACE_Throw_Settings ACE_Throw_GetSettings()
	{
		if (!m_ACE_Throw_Settings)
		{
			m_ACE_Throw_Settings = ACE_Throw_Settings.Load();
			m_ACE_Throw_Settings.Init();
			m_bACE_Throw_Underhand = m_ACE_Throw_Settings.m_bStartUnderhand;
			m_iACE_Throw_OverhandPower = m_ACE_Throw_Settings.m_iOverhandPower;
			m_iACE_Throw_UnderhandPower = m_ACE_Throw_Settings.m_iUnderhandPower;
		}

		return m_ACE_Throw_Settings;
	}

	//------------------------------------------------------------------------------------------------
	static IEntity ACE_Throw_Grenade(CharacterControllerComponent controller)
	{
		if (!controller || controller.GetLifeState() != ECharacterLifeState.ALIVE || controller.IsUnconscious())
			return null;

		BaseWeaponManagerComponent manager = controller.GetWeaponManagerComponent();
		if (!manager)
			return null;

		BaseWeaponComponent weapon = manager.GetCurrentWeapon();
		if (!weapon)
			return null;

		IEntity item = weapon.GetOwner();
		if (!item || !item.FindComponent(GrenadeMoveComponent))
			return null;

		return item;
	}

	//------------------------------------------------------------------------------------------------
	protected bool ACE_Throw_Holding(CharacterControllerComponent controller, IEntity grenade)
	{
		CharacterAnimationComponent animation = controller.GetAnimationComponent();
		if (!animation)
			return false;

		SCR_CharacterCommandHandlerComponent handler = SCR_CharacterCommandHandlerComponent.Cast(animation.GetCommandHandler());
		return handler && handler.ACE_Throw_IsHolding(grenade);
	}

	//------------------------------------------------------------------------------------------------
	protected bool ACE_Throw_CanUnderhand()
	{
		ChimeraCharacter character = ChimeraCharacter.Cast(GetControlledEntity());
		return character && character.GetCharacterController().GetStance() != ECharacterStance.PRONE;
	}

	//------------------------------------------------------------------------------------------------
	//! Keep the preferred style when going prone, but resolve the actual throw from the current stance.
	bool ACE_Throw_IsLow()
	{
		ACE_Throw_GetSettings();
		return m_bACE_Throw_Underhand && ACE_Throw_CanUnderhand();
	}

	//------------------------------------------------------------------------------------------------
	int ACE_Throw_Power()
	{
		if (ACE_Throw_IsLow())
			return m_iACE_Throw_UnderhandPower;

		return m_iACE_Throw_OverhandPower;
	}

	//------------------------------------------------------------------------------------------------
	protected void ACE_Throw_SetPower(int power)
	{
		if (ACE_Throw_IsLow())
			m_iACE_Throw_UnderhandPower = power;
		else
			m_iACE_Throw_OverhandPower = power;
	}

	//------------------------------------------------------------------------------------------------
	void ACE_Throw_Release(CharacterControllerComponent controller, IEntity grenade, bool low, vector direction, int power)
	{
		ChimeraCharacter character = ChimeraCharacter.Cast(GetControlledEntity());
		if (!character || character.GetCharacterController() != controller)
			return;

		// Underhand releases directly from the animated palm.
		if (!low)
			ACE_Throw_PositionOverhand(character, grenade, direction);

		// Throw emits SOUND_THROWN synchronously. Suppress only the cooker's replay.
		SoundComponent sound;
		if (grenade == m_ACE_Throw_Live)
			sound = m_ACE_Throw_CookSound;

		controller.GetWeaponManagerComponent().Throw(direction, ACE_Throw_GetSettings().Scale(power));

		if (sound)
			sound.TerminateAll();
	}

	//------------------------------------------------------------------------------------------------
	protected void ACE_Throw_PositionOverhand(ChimeraCharacter character, IEntity grenade, vector direction)
	{
		// The equipped item is parented to an animated socket. Use world space explicitly.
		vector transform[4];
		grenade.GetWorldTransform(transform);
		vector hand = transform[3];
		vector release = ACE_Throw_Trajectory.Origin(character, grenade, direction, false);
		transform[3] = release;
		grenade.SetWorldTransform(transform);
		if (vector.DistanceSq(grenade.GetOrigin(), release) > 0.01)
		{
			transform[3] = hand;
			grenade.SetWorldTransform(transform);
		}
	}

	//------------------------------------------------------------------------------------------------
	override void OnUpdate(float timeSlice)
	{
		super.OnUpdate(timeSlice);
		if (this != GetGame().GetPlayerController())
			return;

		ChimeraCharacter character = ChimeraCharacter.Cast(GetControlledEntity());
		if (!character)
			return;

		CharacterControllerComponent controller = character.GetCharacterController();
		IEntity grenade = ACE_Throw_Grenade(controller);
		if (!grenade)
			return;

		InputManager input = GetGame().GetInputManager();
		if (!input || GetGame().GetMenuManager().GetTopMenu())
			return;

		input.ActivateContext("ACE_Throw_GrenadeContext");
		ACE_Throw_Settings settings = ACE_Throw_GetSettings();
		bool toggle = input.GetActionValue("ACE_Throw_Arc") > 0.5 && ACE_Throw_CanUnderhand();
		if (toggle)
			m_bACE_Throw_Underhand = !m_bACE_Throw_Underhand;

		int power = ACE_Throw_Power();
		bool holding = ACE_Throw_Holding(controller, grenade);
		if (holding)
		{
			input.ActivateContext("ACE_Throw_AimContext");
			// Read the signed relative wheel delta once, including consecutive equal ticks.
			float wheel = input.GetActionValue("ACE_Throw_Power");
			if (wheel != 0)
			{
				input.SetActionValue("ACE_Throw_Power", 0);
				if (wheel > 0)
					power++;
				else
					power--;
			}
		}

		power = Math.ClampInt(power, 1, settings.m_iPowerLevels);
		if (toggle || power != ACE_Throw_Power())
		{
			ACE_Throw_SetPower(power);
			if (!Replication.IsServer())
				Rpc(RpcAsk_ACE_Throw_Select, m_bACE_Throw_Underhand, m_iACE_Throw_OverhandPower, m_iACE_Throw_UnderhandPower);
		}

		if (!holding)
			return;

		if (settings.m_bAllowCooking && grenade.FindComponent(TimerTriggerComponent))
			input.ActivateContext("ACE_Throw_CookContext");

		if (input.IsContextActive("ACE_Throw_CookContext") && input.GetActionValue("ACE_Throw_Cook") > 0.5 && grenade != m_ACE_Throw_Live)
		{
			RplComponent replica = RplComponent.Cast(grenade.FindComponent(RplComponent));
			if (Replication.IsServer())
				ACE_Throw_Cook(controller, grenade);
			else if (replica)
				Rpc(RpcAsk_ACE_Throw_Cook, replica.Id());
		}

		if (!settings.m_bShowTrajectory && !settings.m_bShowLandingDot)
			return;

		bool low = ACE_Throw_IsLow();
		vector direction = ACE_Throw_Trajectory.Direction(character, low, settings.m_fUnderhandDrop);
		vector origin = ACE_Throw_Trajectory.Origin(character, grenade, direction, low);
		vector velocity = ACE_Throw_Trajectory.PreviewVelocity(character, origin, direction, settings.Scale(power));
		ACE_Throw_Trajectory.Draw(character, origin, velocity, settings, grenade == m_ACE_Throw_Live);
	}

	//------------------------------------------------------------------------------------------------
	string ACE_Throw_Label(string action)
	{
		switch (action)
		{
			case "ACE_Throw_Arc":
				if (ACE_Throw_IsLow())
					return "#ACE_Throw-Underhand";
				return "#ACE_Throw-Overhand";

			case "ACE_Throw_Power":
				string label = "#ACE_Throw-Power";
				if (!ACE_Throw_CanUnderhand())
					label = "#ACE_Throw-PronePower";

				return WidgetManager.Translate(label, ACE_Throw_Power().ToString(), ACE_Throw_GetSettings().m_iPowerLevels.ToString());

			case "ACE_Throw_Cook":
				return "#ACE_Throw-Cook";
		}

		return string.Empty;
	}

	//------------------------------------------------------------------------------------------------
	bool ACE_Throw_CanShow(string action)
	{
		if (action == "ACE_Throw_Arc")
			return ACE_Throw_CanUnderhand();

		if (action != "ACE_Throw_Cook")
			return true;

		ChimeraCharacter character = ChimeraCharacter.Cast(GetControlledEntity());
		if (!character)
			return false;

		IEntity grenade = ACE_Throw_Grenade(character.GetCharacterController());
		if (!grenade || grenade == m_ACE_Throw_Live)
			return false;

		TimerTriggerComponent timer = TimerTriggerComponent.Cast(grenade.FindComponent(TimerTriggerComponent));
		return ACE_Throw_GetSettings().m_bAllowCooking && timer && timer.GetTimer() > 0;
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	protected void RpcAsk_ACE_Throw_Select(bool underhand, int overhandPower, int underhandPower)
	{
		ACE_Throw_Settings settings = ACE_Throw_GetSettings();
		m_bACE_Throw_Underhand = underhand;
		m_iACE_Throw_OverhandPower = Math.ClampInt(overhandPower, 1, settings.m_iPowerLevels);
		m_iACE_Throw_UnderhandPower = Math.ClampInt(underhandPower, 1, settings.m_iPowerLevels);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	protected void RpcAsk_ACE_Throw_Cook(RplId id)
	{
		ChimeraCharacter character = ChimeraCharacter.Cast(GetControlledEntity());
		if (!character)
			return;

		CharacterControllerComponent controller = character.GetCharacterController();
		IEntity grenade = ACE_Throw_Grenade(controller);
		if (!grenade)
			return;

		RplComponent replica = RplComponent.Cast(grenade.FindComponent(RplComponent));
		if (replica && replica.Id() == id)
			ACE_Throw_Cook(controller, grenade);
	}

	//------------------------------------------------------------------------------------------------
	protected void ACE_Throw_Cook(CharacterControllerComponent controller, IEntity grenade)
	{
		if (!Replication.IsServer() || grenade == m_ACE_Throw_Live)
			return;

		if (!ACE_Throw_Holding(controller, grenade))
			return;

		TimerTriggerComponent timer = TimerTriggerComponent.Cast(grenade.FindComponent(TimerTriggerComponent));
		if (!ACE_Throw_GetSettings().m_bAllowCooking || !timer || timer.GetTimer() <= 0)
			return;

		timer.SetLive();
		ACE_Throw_ConfirmCook(grenade);
		if (this != GetGame().GetPlayerController())
			Rpc(RpcDo_ACE_Throw_Cook, RplComponent.Cast(grenade.FindComponent(RplComponent)).Id());
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	protected void RpcDo_ACE_Throw_Cook(RplId id)
	{
		ChimeraCharacter character = ChimeraCharacter.Cast(GetControlledEntity());
		if (!character)
			return;

		IEntity item = ACE_Throw_Grenade(character.GetCharacterController());
		if (!item)
			return;

		RplComponent replica = RplComponent.Cast(item.FindComponent(RplComponent));
		if (!replica || replica.Id() != id)
			return;

		ACE_Throw_ConfirmCook(item);
	}

	//------------------------------------------------------------------------------------------------
	//! Use the grenade's own safety lever or fuze pop once the server accepts cooking.
	protected void ACE_Throw_ConfirmCook(IEntity grenade)
	{
		if (grenade == m_ACE_Throw_Live)
			return;

		m_ACE_Throw_Live = grenade;
		m_ACE_Throw_CookSound = null;
		if (this != GetGame().GetPlayerController())
			return;

		SoundComponent sound = SoundComponent.Cast(grenade.FindComponent(SoundComponent));
		if (!sound)
			return;

		int eventIndex = sound.GetEventIndex("SOUND_THROWN");
		if (eventIndex < 0)
			return;

		AudioHandle handle = sound.SoundEvent("SOUND_THROWN");
		if (sound.IsHandleValid(handle))
			m_ACE_Throw_CookSound = sound;
	}
}
