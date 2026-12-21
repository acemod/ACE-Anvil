//------------------------------------------------------------------------------------------------
modded class SCR_CharacterCommandHandlerComponent
{
	// The stock pin pull still rotates the shoulder until the ready pose settles.
	protected static const float ACE_Throw_READY_TIME = 1.20;
	// Release before the native detach event, while the weapon manager still owns the grenade.
	protected static const float ACE_Throw_RELEASE_TIME = 0.36;
	protected IEntity m_ACE_Throw_Held;
	protected IEntity m_ACE_Throw_Pending;
	protected SCR_PlayerController m_ACE_Throw_Player;
	protected bool m_bACE_Throw_Low;
	protected bool m_bACE_Throw_Swing;
	protected float m_fACE_Throw_Elapsed;
	protected vector m_vACE_Throw_Aim;
	protected int m_iACE_Throw_Power;
	protected bool m_bACE_Throw_InStroke;
	protected bool m_bACE_Throw_Underhand;
	protected float m_fACE_Throw_Effort = 1;

	//------------------------------------------------------------------------------------------------
	bool ACE_Throw_IsHolding(IEntity grenade)
	{
		return m_ACE_Throw_Held == grenade && IsThrowingAction();
	}

	//------------------------------------------------------------------------------------------------
	//! A tap queues the release while the stock pin pull is still playing.
	bool ACE_Throw_IsPending(IEntity grenade)
	{
		return m_ACE_Throw_Pending == grenade && IsThrowingAction();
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
	//! Effort controls reach and follow-through. The release clock is independent of power.
	protected void ACE_Throw_SetEffort(float effort)
	{
		if (m_fACE_Throw_Effort == effort)
			return;

		CharacterAnimationComponent anim = GetControllerComponent().GetAnimationComponent();
		anim.SetVariableFloat(anim.BindVariableFloat("ACE_Throw_Effort"), effort);
		m_fACE_Throw_Effort = effort;
	}

	//------------------------------------------------------------------------------------------------
	protected void ACE_Throw_LockPower()
	{
		m_iACE_Throw_Power = m_ACE_Throw_Player.ACE_Throw_Power();
		int levels = m_ACE_Throw_Player.ACE_Throw_GetSettings().m_iPowerLevels;
		float effort = (m_iACE_Throw_Power - 1.0) / (levels - 1);
		ACE_Throw_SetEffort(effort);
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
		m_bACE_Throw_InStroke = false;
		m_bACE_Throw_Underhand = false;
		ACE_Throw_SetEffort(1);
		m_ACE_Throw_Held = null;
		m_ACE_Throw_Pending = null;
		m_ACE_Throw_Player = null;
		m_fACE_Throw_Elapsed = 0;
	}

	//------------------------------------------------------------------------------------------------
	//! Release on the forward stroke at the native playback speed.
	protected void ACE_Throw_Advance(CharacterControllerComponent controller, float dt)
	{
		m_fACE_Throw_Elapsed += dt;
		if (m_ACE_Throw_Pending && m_fACE_Throw_Elapsed >= ACE_Throw_RELEASE_TIME)
		{
			IEntity grenade = m_ACE_Throw_Pending;
			m_ACE_Throw_Pending = null;
			if (grenade == SCR_PlayerController.ACE_Throw_Grenade(controller) && m_ACE_Throw_Player)
				m_ACE_Throw_Player.ACE_Throw_Release(controller, m_bACE_Throw_Underhand, m_vACE_Throw_Aim, m_iACE_Throw_Power);
		}

		if (!m_bACE_Throw_Underhand)
			return;

		// Ease out of light underhand tosses earlier, after the grenade has left.
		float fadeStart = Math.Lerp(0.47, 0.63, m_fACE_Throw_Effort);
		if (m_fACE_Throw_Elapsed >= fadeStart + 0.33)
			ACE_Throw_Reset();
		else if (m_fACE_Throw_Elapsed >= fadeStart)
			ACE_Throw_Pose(false, true);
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
		if (!held && !canceled && m_ACE_Throw_Held && m_ACE_Throw_Player && m_ACE_Throw_Held == SCR_PlayerController.ACE_Throw_Grenade(controller))
		{
			m_bACE_Throw_Underhand = m_ACE_Throw_Player.ACE_Throw_IsLow();
			m_vACE_Throw_Aim = ACE_Throw_Trajectory.Direction(ChimeraCharacter.Cast(GetCharacter()), m_bACE_Throw_Underhand, m_ACE_Throw_Player.ACE_Throw_GetSettings().m_fUnderhandDrop);
			ACE_Throw_LockPower();
			m_ACE_Throw_Pending = m_ACE_Throw_Held;
			m_ACE_Throw_Held = null;
		}

		bool windingUp = m_ACE_Throw_Pending && !m_bACE_Throw_InStroke && !canceled;
		if (windingUp)
		{
			if (m_bACE_Throw_Underhand && controller.GetStance() == ECharacterStance.PRONE)
			{
				m_bACE_Throw_Underhand = false;
				m_vACE_Throw_Aim = ACE_Throw_Trajectory.Direction(ChimeraCharacter.Cast(GetCharacter()), false, 0);
				ACE_Throw_LockPower();
			}

			pInputCtx.SetThrow(m_fACE_Throw_Elapsed < ACE_Throw_READY_TIME);
		}

		bool active = HandleThrowingDefault(pInputCtx, pDt, pCurrentCommandID);
		if (!active || canceled)
		{
			if (m_bACE_Throw_InStroke || m_ACE_Throw_Player || m_ACE_Throw_Held || m_ACE_Throw_Pending || m_bACE_Throw_Low || m_bACE_Throw_Swing)
				ACE_Throw_Reset();

			return active;
		}

		if (m_bACE_Throw_InStroke)
		{
			ACE_Throw_Advance(controller, pDt);
			return active;
		}

		if (windingUp)
		{
			if (m_fACE_Throw_Elapsed < ACE_Throw_READY_TIME)
			{
				m_fACE_Throw_Elapsed += pDt;
				ACE_Throw_Pose(m_bACE_Throw_Underhand && m_fACE_Throw_Elapsed > 0.38, false);
				return active;
			}

			m_fACE_Throw_Elapsed = 0;
			ACE_Throw_Pose(m_bACE_Throw_Underhand, m_bACE_Throw_Underhand);
			m_bACE_Throw_InStroke = true;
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

		m_ACE_Throw_Held = null;
		return active;
	}
}
