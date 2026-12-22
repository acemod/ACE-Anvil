//------------------------------------------------------------------------------------------------
modded class SCR_CharacterCommandHandlerComponent
{
	protected static const float ACE_Throwing_PREVIEW_DELAY = 0.20;
	// Keep both hands on the native pull until the ring clears the grenade.
	protected static const float ACE_Throwing_PIN_PULL_TIME = 0.80;
	// The stock pin pull still rotates the shoulder until the ready pose settles.
	protected static const float ACE_Throwing_READY_TIME = 1.20;
	// Release before the native detach event, while the weapon manager still owns the grenade.
	protected static const float ACE_Throwing_RELEASE_TIME = 0.36;
	protected IEntity m_ACE_Throwing_Held;
	protected IEntity m_ACE_Throwing_Pending;
	protected SCR_PlayerController m_ACE_Throwing_Player;
	protected bool m_bACE_Throwing_Low;
	protected bool m_bACE_Throwing_Swing;
	protected float m_fACE_Throwing_Elapsed;
	protected vector m_vACE_Throwing_Aim;
	protected int m_iACE_Throwing_Power;
	protected bool m_bACE_Throwing_InStroke;
	protected bool m_bACE_Throwing_Underhand;
	protected float m_fACE_Throwing_Effort = 1;

	//------------------------------------------------------------------------------------------------
	bool ACE_Throwing_IsHolding(IEntity grenade)
	{
		return m_ACE_Throwing_Held == grenade && IsThrowingAction();
	}

	//------------------------------------------------------------------------------------------------
	bool ACE_Throwing_IsPreviewReady()
	{
		return m_ACE_Throwing_Held && m_fACE_Throwing_Elapsed >= ACE_Throwing_PREVIEW_DELAY;
	}

	//------------------------------------------------------------------------------------------------
	//! A tap queues the release while the stock pin pull is still playing.
	bool ACE_Throwing_IsPending(IEntity grenade)
	{
		return m_ACE_Throwing_Pending == grenade && IsThrowingAction();
	}

	//------------------------------------------------------------------------------------------------
	protected SCR_PlayerController ACE_Throwing_Owner()
	{
		PlayerManager players = GetGame().GetPlayerManager();
		int id = players.GetPlayerIdFromControlledEntity(GetCharacter());
		if (id <= 0)
			return null;

		return SCR_PlayerController.Cast(players.GetPlayerController(id));
	}

	//------------------------------------------------------------------------------------------------
	//! Effort controls reach and follow-through. The release clock is independent of power.
	protected void ACE_Throwing_SetEffort(float effort)
	{
		if (m_fACE_Throwing_Effort == effort)
			return;

		CharacterAnimationComponent anim = GetControllerComponent().GetAnimationComponent();
		anim.SetVariableFloat(anim.BindVariableFloat("ACE_Throwing_Effort"), effort);
		m_fACE_Throwing_Effort = effort;
	}

	//------------------------------------------------------------------------------------------------
	protected void ACE_Throwing_LockPower()
	{
		m_iACE_Throwing_Power = m_ACE_Throwing_Player.ACE_Throwing_Power();
		int levels = m_ACE_Throwing_Player.ACE_Throwing_GetSettings().m_iPowerLevels;
		float effort = (m_iACE_Throwing_Power - 1.0) / (levels - 1);
		ACE_Throwing_SetEffort(effort);
	}

	//------------------------------------------------------------------------------------------------
	//! Both controls are synchronized graph variables. Write only on phase changes.
	protected void ACE_Throwing_Pose(bool low, bool swing)
	{
		if (low == m_bACE_Throwing_Low && swing == m_bACE_Throwing_Swing)
			return;

		CharacterAnimationComponent anim = GetControllerComponent().GetAnimationComponent();
		if (low != m_bACE_Throwing_Low)
			anim.SetVariableBool(anim.BindVariableBool("ACE_Throwing_Low"), low);

		if (swing != m_bACE_Throwing_Swing)
			anim.SetVariableBool(anim.BindVariableBool("ACE_Throwing_Swing"), swing);

		m_bACE_Throwing_Low = low;
		m_bACE_Throwing_Swing = swing;
	}

	//------------------------------------------------------------------------------------------------
	protected void ACE_Throwing_Reset()
	{
		ACE_Throwing_Pose(false, false);
		m_bACE_Throwing_InStroke = false;
		m_bACE_Throwing_Underhand = false;
		ACE_Throwing_SetEffort(1);
		m_ACE_Throwing_Held = null;
		m_ACE_Throwing_Pending = null;
		m_ACE_Throwing_Player = null;
		m_fACE_Throwing_Elapsed = 0;
	}

	//------------------------------------------------------------------------------------------------
	//! Release on the forward stroke at the native playback speed.
	protected void ACE_Throwing_Advance(CharacterControllerComponent controller, float dt)
	{
		m_fACE_Throwing_Elapsed += dt;
		if (m_ACE_Throwing_Pending && m_fACE_Throwing_Elapsed >= ACE_Throwing_RELEASE_TIME)
		{
			IEntity grenade = m_ACE_Throwing_Pending;
			m_ACE_Throwing_Pending = null;
			if (grenade == SCR_PlayerController.ACE_Throwing_Grenade(controller) && m_ACE_Throwing_Player)
				m_ACE_Throwing_Player.ACE_Throwing_Release(controller, m_bACE_Throwing_Underhand, m_vACE_Throwing_Aim, m_iACE_Throwing_Power);
		}

		if (!m_bACE_Throwing_Underhand)
			return;

		// Ease out of light underhand tosses earlier, after the grenade has left.
		float fadeStart = Math.Lerp(0.47, 0.63, m_fACE_Throwing_Effort);
		if (m_fACE_Throwing_Elapsed >= fadeStart + 0.33)
			ACE_Throwing_Reset();
		else if (m_fACE_Throwing_Elapsed >= fadeStart)
			ACE_Throwing_Pose(false, true);
	}

	//------------------------------------------------------------------------------------------------
	//! The native release has no direction/force callback. Keep its pin, cancel and recovery states.
	override bool HandleThrowing(CharacterInputContext pInputCtx, float pDt, int pCurrentCommandID)
	{
		bool held = pInputCtx.GetThrow();
		bool canceled = pInputCtx.IsThrowCanceled();

		// A tap can end before the pin pull. Starting the release clock here
		// would detach the grenade before the native throw can recover.
		CharacterControllerComponent controller = GetControllerComponent();
		if (!held && !canceled && m_ACE_Throwing_Held && m_ACE_Throwing_Player && m_ACE_Throwing_Held == SCR_PlayerController.ACE_Throwing_Grenade(controller))
		{
			m_bACE_Throwing_Underhand = m_ACE_Throwing_Player.ACE_Throwing_IsLow();
			m_vACE_Throwing_Aim = ACE_Throwing_Trajectory.Direction(ChimeraCharacter.Cast(GetCharacter()), m_bACE_Throwing_Underhand, m_ACE_Throwing_Player.ACE_Throwing_GetSettings().m_fUnderhandDrop);
			ACE_Throwing_LockPower();
			m_ACE_Throwing_Pending = m_ACE_Throwing_Held;
			m_ACE_Throwing_Held = null;
		}

		bool windingUp = m_ACE_Throwing_Pending && !m_bACE_Throwing_InStroke && !canceled;
		if (windingUp)
		{
			if (m_bACE_Throwing_Underhand && controller.GetStance() == ECharacterStance.PRONE)
			{
				m_bACE_Throwing_Underhand = false;
				m_vACE_Throwing_Aim = ACE_Throwing_Trajectory.Direction(ChimeraCharacter.Cast(GetCharacter()), false, 0);
				ACE_Throwing_LockPower();
			}

			pInputCtx.SetThrow(m_fACE_Throwing_Elapsed < ACE_Throwing_READY_TIME);
		}

		bool active = HandleThrowingDefault(pInputCtx, pDt, pCurrentCommandID);
		if (!active || canceled)
		{
			if (m_bACE_Throwing_InStroke || m_ACE_Throwing_Player || m_ACE_Throwing_Held || m_ACE_Throwing_Pending || m_bACE_Throwing_Low || m_bACE_Throwing_Swing)
				ACE_Throwing_Reset();

			return active;
		}

		if (m_bACE_Throwing_InStroke)
		{
			ACE_Throwing_Advance(controller, pDt);
			return active;
		}

		if (windingUp)
		{
			if (m_fACE_Throwing_Elapsed < ACE_Throwing_READY_TIME)
			{
				m_fACE_Throwing_Elapsed += pDt;
				ACE_Throwing_Pose(m_bACE_Throwing_Underhand && m_fACE_Throwing_Elapsed > ACE_Throwing_PIN_PULL_TIME, false);
				return active;
			}

			m_fACE_Throwing_Elapsed = 0;
			ACE_Throwing_Pose(m_bACE_Throwing_Underhand, m_bACE_Throwing_Underhand);
			m_bACE_Throwing_InStroke = true;
			return active;
		}

		if (held)
		{
			if (!m_ACE_Throwing_Player)
				m_ACE_Throwing_Player = ACE_Throwing_Owner();

			if (!m_ACE_Throwing_Player || (!Replication.IsServer() && m_ACE_Throwing_Player != GetGame().GetPlayerController()))
				return active;

			m_ACE_Throwing_Held = SCR_PlayerController.ACE_Throwing_Grenade(controller);
			m_fACE_Throwing_Elapsed += pDt;
			// Leave the initial two-handed pin pull visible.
			ACE_Throwing_Pose(m_ACE_Throwing_Held && m_fACE_Throwing_Elapsed > ACE_Throwing_PIN_PULL_TIME && m_ACE_Throwing_Player.ACE_Throwing_IsLow(), false);
			return active;
		}

		m_ACE_Throwing_Held = null;
		return active;
	}
}
