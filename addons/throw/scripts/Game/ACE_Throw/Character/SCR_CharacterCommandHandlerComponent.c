//------------------------------------------------------------------------------------------------
modded class SCR_CharacterCommandHandlerComponent
{
	protected IEntity m_ACE_Throw_Held;
	protected IEntity m_ACE_Throw_Pending;
	protected SCR_PlayerController m_ACE_Throw_Player;
	protected bool m_bACE_Throw_Low;
	protected bool m_bACE_Throw_Swing;
	protected float m_fACE_Throw_Elapsed;
	protected vector m_vACE_Throw_Aim;
	protected int m_iACE_Throw_Power;

	//------------------------------------------------------------------------------------------------
	bool ACE_Throw_IsHolding(IEntity grenade)
	{
		return m_ACE_Throw_Held == grenade && IsThrowingAction();
	}

	//------------------------------------------------------------------------------------------------
	protected SCR_PlayerController ACE_Throw_Owner()
	{
		PlayerManager players = GetGame().GetPlayerManager();
		int id = players.GetPlayerIdFromControlledEntity(GetCharacter());
		if (id <= 0)
			return null;

		return SCR_PlayerController.Cast(players.GetPlayerController(id));
	}

	//------------------------------------------------------------------------------------------------
	//! Both controls are synchronized graph variables. Write only on phase changes.
	protected void ACE_Throw_Pose(bool low, bool swing)
	{
		if (low == m_bACE_Throw_Low && swing == m_bACE_Throw_Swing)
			return;

		CharacterAnimationComponent anim = GetControllerComponent().GetAnimationComponent();
		if (low != m_bACE_Throw_Low)
			anim.SetVariableBool(anim.BindVariableBool("ACE_Throw_Low"), low);

		if (swing != m_bACE_Throw_Swing)
			anim.SetVariableBool(anim.BindVariableBool("ACE_Throw_Swing"), swing);

		m_bACE_Throw_Low = low;
		m_bACE_Throw_Swing = swing;
	}

	//------------------------------------------------------------------------------------------------
	protected void ACE_Throw_Reset()
	{
		ACE_Throw_Pose(false, false);
		m_ACE_Throw_Held = null;
		m_ACE_Throw_Pending = null;
		m_ACE_Throw_Player = null;
		m_fACE_Throw_Elapsed = 0;
	}

	//------------------------------------------------------------------------------------------------
	protected void ACE_Throw_Advance(CharacterControllerComponent controller, float dt)
	{
		m_fACE_Throw_Elapsed += dt;
		// Detach at the low point of the forward swing, around frame 11 at 30 Hz. Let the native state machine handle recovery.
		if (m_ACE_Throw_Pending && m_fACE_Throw_Elapsed >= 0.36)
		{
			IEntity grenade = m_ACE_Throw_Pending;
			m_ACE_Throw_Pending = null;
			if (grenade == SCR_PlayerController.ACE_Throw_Grenade(controller) && m_ACE_Throw_Player)
				m_ACE_Throw_Player.ACE_Throw_Release(controller, grenade, true, m_vACE_Throw_Aim, m_iACE_Throw_Power);
		}

		// Fade to the moving base pose while the hand is following through.
		if (m_fACE_Throw_Elapsed >= 0.96)
			ACE_Throw_Reset();
		else if (m_fACE_Throw_Elapsed >= 0.63)
			ACE_Throw_Pose(false, true);
	}

	//------------------------------------------------------------------------------------------------
	//! The native release has no direction/force callback. Keep its pin, cancel and recovery states.
	override bool HandleThrowing(CharacterInputContext pInputCtx, float pDt, int pCurrentCommandID)
	{
		bool held = pInputCtx.GetThrow();
		bool canceled = pInputCtx.IsThrowCanceled();

		// A quick tap can end during the pin pull. Keep the native hold until the arms settle.
		if (!held && !canceled && m_ACE_Throw_Held && m_ACE_Throw_Player && m_ACE_Throw_Player.ACE_Throw_IsLow())
		{
			m_vACE_Throw_Aim = ACE_Throw_Trajectory.Direction(ChimeraCharacter.Cast(GetCharacter()), true, m_ACE_Throw_Player.ACE_Throw_GetSettings().m_fUnderhandDrop);
			m_iACE_Throw_Power = m_ACE_Throw_Player.ACE_Throw_Power();
			m_ACE_Throw_Pending = m_ACE_Throw_Held;
			m_ACE_Throw_Held = null;
		}

		// A stance change during the wind-up must also use the prone release path.
		if (m_ACE_Throw_Pending && GetControllerComponent().GetStance() == ECharacterStance.PRONE)
		{
			m_ACE_Throw_Held = m_ACE_Throw_Pending;
			m_ACE_Throw_Pending = null;
			ACE_Throw_Pose(false, false);
			held = false;
			pInputCtx.SetThrow(false);
		}

		bool windingUp = m_ACE_Throw_Pending && !m_bACE_Throw_Swing && !canceled;
		if (windingUp)
			pInputCtx.SetThrow(m_fACE_Throw_Elapsed < 0.92);

		bool active = HandleThrowingDefault(pInputCtx, pDt, pCurrentCommandID);
		if (!active || canceled)
		{
			if (m_ACE_Throw_Player || m_ACE_Throw_Held || m_ACE_Throw_Pending || m_bACE_Throw_Low || m_bACE_Throw_Swing)
				ACE_Throw_Reset();

			return active;
		}

		CharacterControllerComponent controller = GetControllerComponent();
		if (m_bACE_Throw_Swing)
		{
			ACE_Throw_Advance(controller, pDt);
			return active;
		}

		if (windingUp)
		{
			if (m_fACE_Throw_Elapsed < 0.92)
			{
				m_fACE_Throw_Elapsed += pDt;
				ACE_Throw_Pose(m_fACE_Throw_Elapsed > 0.38, false);
				return active;
			}

			m_fACE_Throw_Elapsed = 0;
			ACE_Throw_Pose(true, true);
			return active;
		}

		if (held)
		{
			if (!m_ACE_Throw_Player)
				m_ACE_Throw_Player = ACE_Throw_Owner();

			if (!m_ACE_Throw_Player || (!Replication.IsServer() && m_ACE_Throw_Player != GetGame().GetPlayerController()))
				return active;

			m_ACE_Throw_Held = SCR_PlayerController.ACE_Throw_Grenade(controller);
			m_fACE_Throw_Elapsed += pDt;
			// Leave the initial two-handed pin pull visible.
			ACE_Throw_Pose(m_ACE_Throw_Held && m_fACE_Throw_Elapsed > 0.38 && m_ACE_Throw_Player.ACE_Throw_IsLow(), false);
			return active;
		}

		IEntity grenade = m_ACE_Throw_Held;
		m_ACE_Throw_Held = null;
		if (!grenade || !m_ACE_Throw_Player || grenade != SCR_PlayerController.ACE_Throw_Grenade(controller))
			return active;

		ACE_Throw_Pose(false, false);
		vector aim = ACE_Throw_Trajectory.Direction(ChimeraCharacter.Cast(GetCharacter()), false, 0);
		m_ACE_Throw_Player.ACE_Throw_Release(controller, grenade, false, aim, m_ACE_Throw_Player.ACE_Throw_Power());
		return active;
	}
}
