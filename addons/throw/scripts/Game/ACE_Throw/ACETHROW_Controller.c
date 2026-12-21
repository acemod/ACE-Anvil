modded class SCR_PlayerController
{
	protected ref ACETHROW_Settings m_ACETHROW_Settings;
	protected bool m_bACETHROW_Underhand;
	protected int m_iACETHROW_OverhandPower;
	protected int m_iACETHROW_UnderhandPower;
	protected IEntity m_ACETHROW_Live;

	//------------------------------------------------------------------------------------------------
	ACETHROW_Settings ACETHROW_GetSettings()
	{
		if (!m_ACETHROW_Settings)
		{
			m_ACETHROW_Settings = ACETHROW_Settings.Load();
			m_ACETHROW_Settings.Validate();
			m_bACETHROW_Underhand = m_ACETHROW_Settings.m_bStartUnderhand;
			m_iACETHROW_OverhandPower = m_ACETHROW_Settings.m_iOverhandPower;
			m_iACETHROW_UnderhandPower = m_ACETHROW_Settings.m_iUnderhandPower;
		}

		return m_ACETHROW_Settings;
	}

	//------------------------------------------------------------------------------------------------
	static IEntity ACETHROW_Grenade(CharacterControllerComponent controller)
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
	protected bool ACETHROW_Holding(CharacterControllerComponent controller, IEntity grenade)
	{
		CharacterAnimationComponent animation = controller.GetAnimationComponent();
		if (!animation)
			return false;

		SCR_CharacterCommandHandlerComponent handler = SCR_CharacterCommandHandlerComponent.Cast(animation.GetCommandHandler());
		return handler && handler.ACETHROW_IsHolding(grenade);
	}

	//------------------------------------------------------------------------------------------------
	protected bool ACETHROW_CanUnderhand()
	{
		ChimeraCharacter character = ChimeraCharacter.Cast(GetControlledEntity());
		return character && character.GetCharacterController().GetStance() != ECharacterStance.PRONE;
	}

	//------------------------------------------------------------------------------------------------
	//! Keep the preferred style when going prone, but resolve the actual throw from the current stance.
	bool ACETHROW_IsLow()
	{
		ACETHROW_GetSettings();
		return m_bACETHROW_Underhand && ACETHROW_CanUnderhand();
	}

	//------------------------------------------------------------------------------------------------
	int ACETHROW_Power()
	{
		if (ACETHROW_IsLow())
			return m_iACETHROW_UnderhandPower;

		return m_iACETHROW_OverhandPower;
	}

	//------------------------------------------------------------------------------------------------
	protected void ACETHROW_SetPower(int power)
	{
		if (ACETHROW_IsLow())
			m_iACETHROW_UnderhandPower = power;
		else
			m_iACETHROW_OverhandPower = power;
	}

	//------------------------------------------------------------------------------------------------
	void ACETHROW_Release(CharacterControllerComponent controller, IEntity grenade, bool low, vector direction, int power)
	{
		ChimeraCharacter character = ChimeraCharacter.Cast(GetControlledEntity());
		if (!character || character.GetCharacterController() != controller)
			return;

		// Detach directly from the animated palm on the forward stroke.
		if (low)
		{
			controller.GetWeaponManagerComponent().Throw(direction, ACETHROW_GetSettings().Scale(power));
			return;
		}

		// The equipped item is parented to an animated socket. Use world space explicitly.
		vector transform[4];
		grenade.GetWorldTransform(transform);
		vector hand = transform[3];
		vector release = ACETHROW_Trajectory.Origin(character, grenade, direction, false);
		transform[3] = release;
		grenade.SetWorldTransform(transform);
		if (vector.DistanceSq(grenade.GetOrigin(), release) > 0.01)
		{
			transform[3] = hand;
			grenade.SetWorldTransform(transform);
		}

		controller.GetWeaponManagerComponent().Throw(direction, ACETHROW_GetSettings().Scale(power));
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
		IEntity grenade = ACETHROW_Grenade(controller);
		if (!grenade)
			return;

		InputManager input = GetGame().GetInputManager();
		if (!input || GetGame().GetMenuManager().GetTopMenu())
			return;

		input.ActivateContext("ACETHROW_GrenadeContext");
		ACETHROW_Settings settings = ACETHROW_GetSettings();
		bool toggle = input.GetActionValue("ACETHROW_Arc") > 0.5 && ACETHROW_CanUnderhand();
		if (toggle)
			m_bACETHROW_Underhand = !m_bACETHROW_Underhand;

		int power = ACETHROW_Power();
		bool holding = ACETHROW_Holding(controller, grenade);
		if (holding)
		{
			input.ActivateContext("ACETHROW_AimContext");
			// Read the signed relative wheel delta once, including consecutive equal ticks.
			float wheel = input.GetActionValue("ACETHROW_Power");
			if (wheel != 0)
			{
				input.SetActionValue("ACETHROW_Power", 0);
				if (wheel > 0)
					power++;
				else
					power--;
			}
		}

		power = Math.ClampInt(power, 1, settings.m_iPowerLevels);
		if (toggle || power != ACETHROW_Power())
		{
			ACETHROW_SetPower(power);
			if (!Replication.IsServer())
				Rpc(RpcAsk_ACETHROW_Select, m_bACETHROW_Underhand, m_iACETHROW_OverhandPower, m_iACETHROW_UnderhandPower);
		}

		if (!holding)
			return;

		if (settings.m_bAllowCooking && grenade.FindComponent(TimerTriggerComponent))
			input.ActivateContext("ACETHROW_CookContext");

		if (input.IsContextActive("ACETHROW_CookContext") && input.GetActionValue("ACETHROW_Cook") > 0.5 && grenade != m_ACETHROW_Live)
		{
			RplComponent replica = RplComponent.Cast(grenade.FindComponent(RplComponent));
			if (Replication.IsServer())
				ACETHROW_Cook(controller, grenade);
			else if (replica)
				Rpc(RpcAsk_ACETHROW_Cook, replica.Id());
		}

		if (!settings.m_bShowTrajectory && !settings.m_bShowLandingDot)
			return;

		bool low = ACETHROW_IsLow();
		vector direction = ACETHROW_Trajectory.Direction(character, low, settings.m_fUnderhandDrop);
		vector origin = ACETHROW_Trajectory.Origin(character, grenade, direction, low);
		vector velocity = ACETHROW_Trajectory.PreviewVelocity(character, origin, direction, settings.Scale(power));
		ACETHROW_Trajectory.Draw(character, origin, velocity, settings, grenade == m_ACETHROW_Live);
	}

	//------------------------------------------------------------------------------------------------
	string ACETHROW_Label(string action)
	{
		switch (action)
		{
			case "ACETHROW_Arc":
				if (ACETHROW_IsLow())
					return "#ACETHROW-Underhand";
				return "#ACETHROW-Overhand";

			case "ACETHROW_Power":
				string label = "#ACETHROW-Power";
				if (!ACETHROW_CanUnderhand())
					label = "#ACETHROW-PronePower";

				return WidgetManager.Translate(label, ACETHROW_Power().ToString(), ACETHROW_GetSettings().m_iPowerLevels.ToString());

			case "ACETHROW_Cook":
				return "#ACETHROW-Cook";
		}

		return string.Empty;
	}

	//------------------------------------------------------------------------------------------------
	bool ACETHROW_CanShow(string action)
	{
		if (action == "ACETHROW_Arc")
			return ACETHROW_CanUnderhand();

		if (action != "ACETHROW_Cook")
			return true;

		ChimeraCharacter character = ChimeraCharacter.Cast(GetControlledEntity());
		if (!character)
			return false;

		IEntity grenade = ACETHROW_Grenade(character.GetCharacterController());
		if (!grenade || grenade == m_ACETHROW_Live)
			return false;

		TimerTriggerComponent timer = TimerTriggerComponent.Cast(grenade.FindComponent(TimerTriggerComponent));
		return ACETHROW_GetSettings().m_bAllowCooking && timer && timer.GetTimer() > 0;
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	protected void RpcAsk_ACETHROW_Select(bool underhand, int overhandPower, int underhandPower)
	{
		ACETHROW_Settings settings = ACETHROW_GetSettings();
		m_bACETHROW_Underhand = underhand;
		m_iACETHROW_OverhandPower = Math.ClampInt(overhandPower, 1, settings.m_iPowerLevels);
		m_iACETHROW_UnderhandPower = Math.ClampInt(underhandPower, 1, settings.m_iPowerLevels);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	protected void RpcAsk_ACETHROW_Cook(RplId id)
	{
		ChimeraCharacter character = ChimeraCharacter.Cast(GetControlledEntity());
		if (!character)
			return;

		CharacterControllerComponent controller = character.GetCharacterController();
		IEntity grenade = ACETHROW_Grenade(controller);
		if (!grenade)
			return;

		RplComponent replica = RplComponent.Cast(grenade.FindComponent(RplComponent));
		if (replica && replica.Id() == id)
			ACETHROW_Cook(controller, grenade);
	}

	//------------------------------------------------------------------------------------------------
	protected void ACETHROW_Cook(CharacterControllerComponent controller, IEntity grenade)
	{
		if (!Replication.IsServer() || grenade == m_ACETHROW_Live)
			return;

		if (!ACETHROW_Holding(controller, grenade))
			return;

		TimerTriggerComponent timer = TimerTriggerComponent.Cast(grenade.FindComponent(TimerTriggerComponent));
		if (!ACETHROW_GetSettings().m_bAllowCooking || !timer || timer.GetTimer() <= 0)
			return;

		timer.SetLive();
		m_ACETHROW_Live = grenade;
		if (this != GetGame().GetPlayerController())
			Rpc(RpcDo_ACETHROW_Cook, RplComponent.Cast(grenade.FindComponent(RplComponent)).Id());
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	protected void RpcDo_ACETHROW_Cook(RplId id)
	{
		ChimeraCharacter character = ChimeraCharacter.Cast(GetControlledEntity());
		if (!character)
			return;

		IEntity item = ACETHROW_Grenade(character.GetCharacterController());
		if (!item)
			return;

		RplComponent replica = RplComponent.Cast(item.FindComponent(RplComponent));
		if (!replica || replica.Id() != id)
			return;

		m_ACETHROW_Live = item;
	}
}
