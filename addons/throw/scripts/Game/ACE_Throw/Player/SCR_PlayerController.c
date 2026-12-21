//------------------------------------------------------------------------------------------------
modded class SCR_PlayerController
{
	protected ref ACE_Throw_Settings m_ACE_Throw_Settings;
	protected bool m_bACE_Throw_Underhand;
	protected int m_iACE_Throw_OverhandPower;
	protected int m_iACE_Throw_UnderhandPower;
	protected IEntity m_ACE_Throw_Live;
	protected ref ACE_Throw_Pin m_ACE_Throw_Pin;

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
	protected SCR_CharacterCommandHandlerComponent ACE_Throw_Handler(CharacterControllerComponent controller)
	{
		CharacterAnimationComponent animation = controller.GetAnimationComponent();
		if (!animation)
			return null;

		return SCR_CharacterCommandHandlerComponent.Cast(animation.GetCommandHandler());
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
	void ACE_Throw_Release(CharacterControllerComponent controller, bool low, vector direction, int power)
	{
		ChimeraCharacter character = ChimeraCharacter.Cast(GetControlledEntity());
		if (!character || character.GetCharacterController() != controller)
			return;

		ACE_Throw_Settings settings = ACE_Throw_GetSettings();
		float scale = settings.Scale(power);
		if (low)
			direction = ACE_Throw_Trajectory.Lob(character, direction, settings.m_fUnderhandLoft, scale);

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
			m_ACE_Throw_Pin = null;
			return;
		}

		CharacterControllerComponent controller = character.GetCharacterController();
		IEntity grenade = ACE_Throw_Grenade(controller);
		if (!grenade)
		{
			m_ACE_Throw_Pin = null;

			return;
		}

		SCR_CharacterCommandHandlerComponent handler = ACE_Throw_Handler(controller);
		bool holding = handler && handler.ACE_Throw_IsHolding(grenade);
		if (holding || (handler && handler.ACE_Throw_IsPending(grenade)))
		{
			if (!m_ACE_Throw_Pin || m_ACE_Throw_Pin.m_Item != grenade)
				m_ACE_Throw_Pin = new ACE_Throw_Pin(character, grenade);

			m_ACE_Throw_Pin.Update(character);
		}
		else
			m_ACE_Throw_Pin = null;

		InputManager input = GetGame().GetInputManager();
		if (!input || GetGame().GetMenuManager().GetTopMenu())
			return;

		input.ActivateContext("ACE_Throw_GrenadeContext");
		ACE_Throw_Settings settings = ACE_Throw_GetSettings();
		bool toggle = input.GetActionValue("ACE_Throw_Arc") > 0.5 && ACE_Throw_CanUnderhand();
		if (toggle)
			m_bACE_Throw_Underhand = !m_bACE_Throw_Underhand;

		int power = ACE_Throw_Power();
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

		if (!settings.m_bShortGuide && !settings.m_bShowTrajectory && !settings.m_bShowLandingDot)
			return;

		bool low = ACE_Throw_IsLow();
		vector direction = ACE_Throw_Trajectory.Direction(character, low, settings.m_fUnderhandDrop);
		float scale = settings.Scale(power);
		if (low)
			direction = ACE_Throw_Trajectory.Lob(character, direction, settings.m_fUnderhandLoft, scale);

		vector origin = ACE_Throw_Trajectory.Origin(character, grenade, direction, low);
		vector velocity = ACE_Throw_Trajectory.PreviewVelocity(character, origin, direction, scale);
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

		SCR_CharacterCommandHandlerComponent handler = ACE_Throw_Handler(controller);
		if (!handler || !handler.ACE_Throw_IsHolding(grenade))
			return;

		TimerTriggerComponent timer = TimerTriggerComponent.Cast(grenade.FindComponent(TimerTriggerComponent));
		if (!ACE_Throw_GetSettings().m_bAllowCooking || !timer || timer.GetTimer() <= 0)
			return;

		timer.SetLive();
		m_ACE_Throw_Live = grenade;
		SCR_CharacterControllerComponent characterController = SCR_CharacterControllerComponent.Cast(controller);
		if (characterController)
			characterController.ACE_Throw_PlayCook(grenade);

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

		m_ACE_Throw_Live = item;
	}
}
