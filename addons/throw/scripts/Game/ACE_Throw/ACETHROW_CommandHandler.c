modded class SCR_CharacterCommandHandlerComponent
{
	protected IEntity m_ACETHROW_Held;
	protected IEntity m_ACETHROW_Pending;
	protected SCR_PlayerController m_ACETHROW_Player;
	protected bool m_bACETHROW_Low;
	protected bool m_bACETHROW_Swing;
	protected float m_fACETHROW_Elapsed;
	protected vector m_vACETHROW_Aim;
	protected int m_iACETHROW_Power;

	//------------------------------------------------------------------------------------------------
	bool ACETHROW_IsHolding(IEntity grenade)
	{
		return m_ACETHROW_Held == grenade && IsThrowingAction();
	}

	//------------------------------------------------------------------------------------------------
	protected SCR_PlayerController ACETHROW_Owner()
	{
		PlayerManager players = GetGame().GetPlayerManager();
		int id = players.GetPlayerIdFromControlledEntity(GetCharacter());
		if (id <= 0)
			return null;

		return SCR_PlayerController.Cast(players.GetPlayerController(id));
	}

	//------------------------------------------------------------------------------------------------
	//! Both controls are synchronized graph variables. Write only on phase changes.
	protected void ACETHROW_Pose(bool low, bool swing)
	{
		if (low == m_bACETHROW_Low && swing == m_bACETHROW_Swing)
			return;

		CharacterAnimationComponent anim = GetControllerComponent().GetAnimationComponent();
		if (low != m_bACETHROW_Low)
			anim.SetVariableBool(anim.BindVariableBool("AceThrowLow"), low);

		if (swing != m_bACETHROW_Swing)
			anim.SetVariableBool(anim.BindVariableBool("AceThrowSwing"), swing);

		m_bACETHROW_Low = low;
		m_bACETHROW_Swing = swing;
	}

	//------------------------------------------------------------------------------------------------
	protected void ACETHROW_Reset()
	{
		ACETHROW_Pose(false, false);
		m_ACETHROW_Held = null;
		m_ACETHROW_Pending = null;
		m_ACETHROW_Player = null;
		m_fACETHROW_Elapsed = 0;
	}

	//------------------------------------------------------------------------------------------------
	protected void ACETHROW_Advance(CharacterControllerComponent controller, float dt)
	{
		m_fACETHROW_Elapsed += dt;
		// Detach at the low point of the forward swing, around frame 11 at 30 Hz. Let the native state machine handle recovery.
		if (m_ACETHROW_Pending && m_fACETHROW_Elapsed >= 0.36)
		{
			IEntity grenade = m_ACETHROW_Pending;
			m_ACETHROW_Pending = null;
			if (grenade == SCR_PlayerController.ACETHROW_Grenade(controller) && m_ACETHROW_Player)
				m_ACETHROW_Player.ACETHROW_Release(controller, grenade, true, m_vACETHROW_Aim, m_iACETHROW_Power);
		}

		// Fade to the moving base pose while the hand is following through.
		if (m_fACETHROW_Elapsed >= 0.96)
			ACETHROW_Reset();
		else if (m_fACETHROW_Elapsed >= 0.63)
			ACETHROW_Pose(false, true);
	}

	//------------------------------------------------------------------------------------------------
	//! The native release has no direction/force callback. Keep its pin, cancel and recovery states.
	override bool HandleThrowing(CharacterInputContext pInputCtx, float pDt, int pCurrentCommandID)
	{
		bool held = pInputCtx.GetThrow();
		bool canceled = pInputCtx.IsThrowCanceled();

		// A quick tap can end during the pin pull. Keep the native hold until the arms settle.
		if (!held && !canceled && m_ACETHROW_Held && m_ACETHROW_Player && m_ACETHROW_Player.ACETHROW_IsLow())
		{
			m_vACETHROW_Aim = ACETHROW_Trajectory.Direction(ChimeraCharacter.Cast(GetCharacter()), true, m_ACETHROW_Player.ACETHROW_GetSettings().m_fUnderhandDrop);
			m_iACETHROW_Power = m_ACETHROW_Player.ACETHROW_Power();
			m_ACETHROW_Pending = m_ACETHROW_Held;
			m_ACETHROW_Held = null;
		}

		// A stance change during the wind-up must also use the prone release path.
		if (m_ACETHROW_Pending && GetControllerComponent().GetStance() == ECharacterStance.PRONE)
		{
			m_ACETHROW_Held = m_ACETHROW_Pending;
			m_ACETHROW_Pending = null;
			ACETHROW_Pose(false, false);
			held = false;
			pInputCtx.SetThrow(false);
		}

		bool windingUp = m_ACETHROW_Pending && !m_bACETHROW_Swing && !canceled;
		if (windingUp)
			pInputCtx.SetThrow(m_fACETHROW_Elapsed < 0.92);

		bool active = HandleThrowingDefault(pInputCtx, pDt, pCurrentCommandID);
		if (!active || canceled)
		{
			if (m_ACETHROW_Player || m_ACETHROW_Held || m_ACETHROW_Pending || m_bACETHROW_Low || m_bACETHROW_Swing)
				ACETHROW_Reset();

			return active;
		}

		CharacterControllerComponent controller = GetControllerComponent();
		if (m_bACETHROW_Swing)
		{
			ACETHROW_Advance(controller, pDt);
			return active;
		}

		if (windingUp)
		{
			if (m_fACETHROW_Elapsed < 0.92)
			{
				m_fACETHROW_Elapsed += pDt;
				ACETHROW_Pose(m_fACETHROW_Elapsed > 0.38, false);
				return active;
			}

			m_fACETHROW_Elapsed = 0;
			ACETHROW_Pose(true, true);
			return active;
		}

		if (held)
		{
			if (!m_ACETHROW_Player)
				m_ACETHROW_Player = ACETHROW_Owner();

			if (!m_ACETHROW_Player || (!Replication.IsServer() && m_ACETHROW_Player != GetGame().GetPlayerController()))
				return active;

			m_ACETHROW_Held = SCR_PlayerController.ACETHROW_Grenade(controller);
			m_fACETHROW_Elapsed += pDt;
			// Leave the initial two-handed pin pull visible.
			ACETHROW_Pose(m_ACETHROW_Held && m_fACETHROW_Elapsed > 0.38 && m_ACETHROW_Player.ACETHROW_IsLow(), false);
			return active;
		}

		IEntity grenade = m_ACETHROW_Held;
		m_ACETHROW_Held = null;
		if (!grenade || !m_ACETHROW_Player || grenade != SCR_PlayerController.ACETHROW_Grenade(controller))
			return active;

		ACETHROW_Pose(false, false);
		vector aim = ACETHROW_Trajectory.Direction(ChimeraCharacter.Cast(GetCharacter()), false, 0);
		m_ACETHROW_Player.ACETHROW_Release(controller, grenade, false, aim, m_ACETHROW_Player.ACETHROW_Power());
		return active;
	}
}
