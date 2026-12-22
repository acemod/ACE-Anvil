//------------------------------------------------------------------------------------------------
modded class SCR_PlayerController
{
	protected ref ACE_Throwing_Settings m_ACE_Throwing_Settings;
	protected bool m_bACE_Throwing_Underhand;
	protected int m_iACE_Throwing_OverhandPower;
	protected int m_iACE_Throwing_UnderhandPower;
	protected IEntity m_ACE_Throwing_Live;
	protected ref ACE_Throwing_Pin m_ACE_Throwing_Pin;

	//------------------------------------------------------------------------------------------------
	ACE_Throwing_Settings ACE_Throwing_GetSettings()
	{
		if (!m_ACE_Throwing_Settings)
		{
			m_ACE_Throwing_Settings = ACE_Throwing_Settings.Load();
			m_ACE_Throwing_Settings.Init();
			m_bACE_Throwing_Underhand = m_ACE_Throwing_Settings.m_bStartUnderhand;
			m_iACE_Throwing_OverhandPower = m_ACE_Throwing_Settings.m_iOverhandPower;
			m_iACE_Throwing_UnderhandPower = m_ACE_Throwing_Settings.m_iUnderhandPower;
		}

		return m_ACE_Throwing_Settings;
	}

	//------------------------------------------------------------------------------------------------
	static IEntity ACE_Throwing_Grenade(CharacterControllerComponent controller)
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
	protected SCR_CharacterCommandHandlerComponent ACE_Throwing_Handler(CharacterControllerComponent controller)
	{
		CharacterAnimationComponent animation = controller.GetAnimationComponent();
		if (!animation)
			return null;

		return SCR_CharacterCommandHandlerComponent.Cast(animation.GetCommandHandler());
	}

	//------------------------------------------------------------------------------------------------
	protected bool ACE_Throwing_CanUnderhand()
	{
		ChimeraCharacter character = ChimeraCharacter.Cast(GetControlledEntity());
		return character && character.GetCharacterController().GetStance() != ECharacterStance.PRONE;
	}

	//------------------------------------------------------------------------------------------------
	//! Keep the preferred style when going prone, but resolve the actual throw from the current stance.
	bool ACE_Throwing_IsLow()
	{
		ACE_Throwing_GetSettings();
		return m_bACE_Throwing_Underhand && ACE_Throwing_CanUnderhand();
	}

	//------------------------------------------------------------------------------------------------
	int ACE_Throwing_Power()
	{
		if (ACE_Throwing_IsLow())
			return m_iACE_Throwing_UnderhandPower;

		return m_iACE_Throwing_OverhandPower;
	}

	//------------------------------------------------------------------------------------------------
	protected void ACE_Throwing_SetPower(int power)
	{
		if (ACE_Throwing_IsLow())
			m_iACE_Throwing_UnderhandPower = power;
		else
			m_iACE_Throwing_OverhandPower = power;
	}

	//------------------------------------------------------------------------------------------------
	void ACE_Throwing_Release(CharacterControllerComponent controller, bool low, vector direction, int power)
	{
		ChimeraCharacter character = ChimeraCharacter.Cast(GetControlledEntity());
		if (!character || character.GetCharacterController() != controller)
			return;

		ACE_Throwing_Settings settings = ACE_Throwing_GetSettings();
		float scale = settings.Scale(power, low);
		if (low)
			direction = ACE_Throwing_Trajectory.Lob(direction, settings, power);

		controller.GetWeaponManagerComponent().Throw(direction, scale);
	}

	//------------------------------------------------------------------------------------------------
	override void OnUpdate(float timeSlice)
	{
		super.OnUpdate(timeSlice);
		if (this != GetGame().GetPlayerController())
			return;

		ChimeraCharacter character = ChimeraCharacter.Cast(GetControlledEntity());
		if (!character)
		{
			m_ACE_Throwing_Pin = null;
			return;
		}

		CharacterControllerComponent controller = character.GetCharacterController();
		IEntity grenade = ACE_Throwing_Grenade(controller);
		if (!grenade)
		{
			m_ACE_Throwing_Pin = null;

			return;
		}

		SCR_CharacterCommandHandlerComponent handler = ACE_Throwing_Handler(controller);
		bool holding = handler && handler.ACE_Throwing_IsHolding(grenade);
		if (holding || (handler && handler.ACE_Throwing_IsPending(grenade)))
		{
			if (!m_ACE_Throwing_Pin || m_ACE_Throwing_Pin.m_Item != grenade)
				m_ACE_Throwing_Pin = new ACE_Throwing_Pin(character, grenade);

			m_ACE_Throwing_Pin.Update(character);
		}
		else
			m_ACE_Throwing_Pin = null;

		InputManager input = GetGame().GetInputManager();
		if (!input || GetGame().GetMenuManager().GetTopMenu())
			return;

		input.ActivateContext("ACE_Throwing_GrenadeContext");
		ACE_Throwing_Settings settings = ACE_Throwing_GetSettings();
		bool toggle = input.GetActionValue("ACE_Throwing_Arc") > 0.5 && ACE_Throwing_CanUnderhand();
		if (toggle)
			m_bACE_Throwing_Underhand = !m_bACE_Throwing_Underhand;

		int power = ACE_Throwing_Power();
		if (holding)
		{
			input.ActivateContext("ACE_Throwing_AimContext");
			// Read the signed relative wheel delta once, including consecutive equal ticks.
			float wheel = input.GetActionValue("ACE_Throwing_Power");
			if (wheel != 0)
			{
				input.SetActionValue("ACE_Throwing_Power", 0);
				if (wheel > 0)
					power++;
				else
					power--;
			}
		}

		power = Math.ClampInt(power, 1, settings.m_iPowerLevels);
		if (toggle || power != ACE_Throwing_Power())
		{
			ACE_Throwing_SetPower(power);
			if (!Replication.IsServer())
				Rpc(RpcAsk_ACE_Throwing_Select, m_bACE_Throwing_Underhand, m_iACE_Throwing_OverhandPower, m_iACE_Throwing_UnderhandPower);
		}

		if (!holding)
			return;

		if (settings.m_bAllowCooking && grenade.FindComponent(TimerTriggerComponent))
			input.ActivateContext("ACE_Throwing_CookContext");

		if (input.IsContextActive("ACE_Throwing_CookContext") && input.GetActionValue("ACE_Throwing_Cook") > 0.5 && grenade != m_ACE_Throwing_Live)
		{
			RplComponent replica = RplComponent.Cast(grenade.FindComponent(RplComponent));
			if (Replication.IsServer())
				ACE_Throwing_Cook(controller, grenade);
			else if (replica)
				Rpc(RpcAsk_ACE_Throwing_Cook, replica.Id());
		}

		// Only delay the guide. Cooking and power selection remain available immediately.
		if (!handler.ACE_Throwing_IsPreviewReady())
			return;

		if (!settings.m_bShortGuide && !settings.m_bShowTrajectory && !settings.m_bShowLandingDot)
			return;

		bool low = ACE_Throwing_IsLow();
		vector direction = ACE_Throwing_Trajectory.Direction(character, low, settings.m_fUnderhandDrop);
		float scale = settings.Scale(power, low);
		if (low)
			direction = ACE_Throwing_Trajectory.Lob(direction, settings, power);

		vector origin = ACE_Throwing_Trajectory.Origin(character, grenade, direction, low);
		vector velocity = ACE_Throwing_Trajectory.PreviewVelocity(character, origin, direction, scale);
		ACE_Throwing_Trajectory.Draw(character, origin, velocity, settings, grenade == m_ACE_Throwing_Live);
	}

	//------------------------------------------------------------------------------------------------
	string ACE_Throwing_Label(string action)
	{
		switch (action)
		{
			case "ACE_Throwing_Arc":
				if (ACE_Throwing_IsLow())
					return "#ACE_Throwing-Underhand";
				return "#ACE_Throwing-Overhand";

			case "ACE_Throwing_Power":
				string label = "#ACE_Throwing-Power";
				if (!ACE_Throwing_CanUnderhand())
					label = "#ACE_Throwing-PronePower";

				return WidgetManager.Translate(label, ACE_Throwing_Power().ToString(), ACE_Throwing_GetSettings().m_iPowerLevels.ToString());

			case "ACE_Throwing_Cook":
				return "#ACE_Throwing-Cook";
		}

		return string.Empty;
	}

	//------------------------------------------------------------------------------------------------
	bool ACE_Throwing_CanShow(string action)
	{
		if (action == "ACE_Throwing_Arc")
			return ACE_Throwing_CanUnderhand();

		if (action != "ACE_Throwing_Cook")
			return true;

		ChimeraCharacter character = ChimeraCharacter.Cast(GetControlledEntity());
		if (!character)
			return false;

		IEntity grenade = ACE_Throwing_Grenade(character.GetCharacterController());
		if (!grenade || grenade == m_ACE_Throwing_Live)
			return false;

		TimerTriggerComponent timer = TimerTriggerComponent.Cast(grenade.FindComponent(TimerTriggerComponent));
		return ACE_Throwing_GetSettings().m_bAllowCooking && timer && timer.GetTimer() > 0;
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	protected void RpcAsk_ACE_Throwing_Select(bool underhand, int overhandPower, int underhandPower)
	{
		ACE_Throwing_Settings settings = ACE_Throwing_GetSettings();
		m_bACE_Throwing_Underhand = underhand;
		m_iACE_Throwing_OverhandPower = Math.ClampInt(overhandPower, 1, settings.m_iPowerLevels);
		m_iACE_Throwing_UnderhandPower = Math.ClampInt(underhandPower, 1, settings.m_iPowerLevels);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	protected void RpcAsk_ACE_Throwing_Cook(RplId id)
	{
		ChimeraCharacter character = ChimeraCharacter.Cast(GetControlledEntity());
		if (!character)
			return;

		CharacterControllerComponent controller = character.GetCharacterController();
		IEntity grenade = ACE_Throwing_Grenade(controller);
		if (!grenade)
			return;

		RplComponent replica = RplComponent.Cast(grenade.FindComponent(RplComponent));
		if (replica && replica.Id() == id)
			ACE_Throwing_Cook(controller, grenade);
	}

	//------------------------------------------------------------------------------------------------
	protected void ACE_Throwing_Cook(CharacterControllerComponent controller, IEntity grenade)
	{
		if (!Replication.IsServer() || grenade == m_ACE_Throwing_Live)
			return;

		SCR_CharacterCommandHandlerComponent handler = ACE_Throwing_Handler(controller);
		if (!handler || !handler.ACE_Throwing_IsHolding(grenade))
			return;

		TimerTriggerComponent timer = TimerTriggerComponent.Cast(grenade.FindComponent(TimerTriggerComponent));
		if (!ACE_Throwing_GetSettings().m_bAllowCooking || !timer || timer.GetTimer() <= 0)
			return;

		timer.SetLive();
		m_ACE_Throwing_Live = grenade;
		SCR_CharacterControllerComponent characterController = SCR_CharacterControllerComponent.Cast(controller);
		if (characterController)
			characterController.ACE_Throwing_PlayCook(grenade);

		if (this != GetGame().GetPlayerController())
			Rpc(RpcDo_ACE_Throwing_Cook, RplComponent.Cast(grenade.FindComponent(RplComponent)).Id());
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	protected void RpcDo_ACE_Throwing_Cook(RplId id)
	{
		ChimeraCharacter character = ChimeraCharacter.Cast(GetControlledEntity());
		if (!character)
			return;

		IEntity item = ACE_Throwing_Grenade(character.GetCharacterController());
		if (!item)
			return;

		RplComponent replica = RplComponent.Cast(item.FindComponent(RplComponent));
		if (!replica || replica.Id() != id)
			return;

		m_ACE_Throwing_Live = item;
	}
}
