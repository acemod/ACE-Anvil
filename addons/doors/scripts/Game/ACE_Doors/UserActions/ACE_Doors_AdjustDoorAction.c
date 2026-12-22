//------------------------------------------------------------------------------------------------
//! Only the player adjusts the opening. AI keeps the door component's own SCR_DoorUserAction.
class ACE_Doors_AdjustDoorAction : ScriptedUserAction
{
	protected static const int STEPS = 20;
	protected static const string SCROLL_ACTION = "SelectAction";

	protected BaseDoorComponent m_Door;
	protected SCR_DoorUserAction m_DoorAction;
	protected int m_iTarget;
	protected bool m_bReverseSwing;
	protected bool m_bListening;
	protected bool m_bPending;

	//------------------------------------------------------------------------------------------------
	override void Init(IEntity pOwnerEntity, GenericComponent pManagerComponent)
	{
		m_Door = BaseDoorComponent.Cast(pOwnerEntity.FindComponent(BaseDoorComponent));
	}

	//------------------------------------------------------------------------------------------------
	//! Component-provided actions may register after the manager's additional actions.
	protected bool CanAdjust(IEntity user)
	{
		if (!m_Door || !user || !EntityUtils.IsPlayer(user))
			return false;

		if (!m_DoorAction)
			m_DoorAction = SCR_AIOpenDoor.FindDoorUserAction(GetOwner());

		if (!m_DoorAction || m_DoorAction.WasDisabledByServer())
			return false;

		return m_DoorAction.CanBeShown(user) && m_DoorAction.CanBePerformed(user);
	}

	//------------------------------------------------------------------------------------------------
	override bool CanBeShownScript(IEntity user)
	{
		return CanAdjust(user);
	}

	//------------------------------------------------------------------------------------------------
	override bool CanBePerformedScript(IEntity user)
	{
		return CanAdjust(user);
	}

	//------------------------------------------------------------------------------------------------
	override void OnActionStart(IEntity pUserEntity)
	{
		if (m_bListening || pUserEntity != SCR_PlayerController.GetLocalControlledEntity() || !CanAdjust(pUserEntity))
			return;

		// Streamed-in doors can have a restored position but a zero control value.
		float position = m_Door.GetNormalizedDoorState();
		m_bReverseSwing = position < 0;
		m_iTarget = Math.Round(position * STEPS);
		m_bListening = true;
		GetGame().GetInputManager().AddActionListener(SCROLL_ACTION, EActionTrigger.VALUE, OnScroll);
	}

	//------------------------------------------------------------------------------------------------
	protected void OnScroll(float value)
	{
		if (value == 0 || !m_bListening)
			return;

		int step = 1;
		if (value < 0)
			step = -1;

		int target = Math.ClampInt(Math.AbsInt(m_iTarget) + step, 0, STEPS);
		if (m_bReverseSwing)
			target = -target;

		if (target == m_iTarget)
			return;

		m_iTarget = target;
		m_bPending = true;
		SetSendActionDataFlag();
	}

	//------------------------------------------------------------------------------------------------
	override float GetActionProgressScript(float fProgress, float timeSlice)
	{
		return Math.InverseLerp(0, STEPS, Math.AbsInt(m_iTarget));
	}

	//------------------------------------------------------------------------------------------------
	//! The door component already replicates its position to observers.
	override bool CanBroadcastScript()
	{
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! The engine can call OnLoadActionData even when no step was written.
	//! Mark an idle hold explicitly so it cannot decode as the minimum target.
	override protected bool OnSaveActionData(ScriptBitWriter writer)
	{
		writer.WriteBool(m_bPending);
		if (m_bPending)
		{
			writer.WriteIntRange(m_iTarget, -STEPS, STEPS);
			if (!Replication.IsServer())
				m_bPending = false;
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	override protected bool OnLoadActionData(ScriptBitReader reader)
	{
		bool hasTarget;
		if (!reader.ReadBool(hasTarget))
			return false;

		if (!hasTarget)
			return true;

		int target;
		if (!reader.ReadIntRange(target, -STEPS, STEPS) || target < -STEPS || target > STEPS)
			return false;

		if (Replication.IsServer())
		{
			m_iTarget = target;
			m_bPending = true;
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Use the performer supplied by the server, never a client-supplied instigator ID.
	override void PerformContinuousAction(IEntity pOwnerEntity, IEntity pUserEntity, float timeSlice)
	{
		if (!m_bPending || !Replication.IsServer())
			return;

		m_bPending = false;
		if (!CanAdjust(pUserEntity))
			return;

		float target = m_iTarget * (1.0 / STEPS);
		if (float.AlmostEqual(target, m_Door.GetControlValue()))
			return;

		// A final small control step can leave AI treating the closed doorway as passable.
		// Restore the component's closed state so traversal requests an open action.
		if (m_iTarget == 0)
		{
			m_Door.InitDoor(0);
			return;
		}

		RplComponent rpl = RplComponent.Cast(pUserEntity.FindComponent(RplComponent));
		if (rpl)
			m_Door.SetControlValue(target, rpl.Id());
	}

	//------------------------------------------------------------------------------------------------
	override void OnActionCanceled(IEntity pOwnerEntity, IEntity pUserEntity)
	{
		m_bPending = false;
		if (!m_bListening)
			return;

		m_bListening = false;
		GetGame().GetInputManager().RemoveActionListener(SCROLL_ACTION, EActionTrigger.VALUE, OnScroll);
	}
}
