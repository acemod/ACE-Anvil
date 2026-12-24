//------------------------------------------------------------------------------------------------
class ACE_AnimationHelperCompartmentClass : GenericEntityClass
{
}

//------------------------------------------------------------------------------------------------
//! Helper compartment for performing a continous animation or pose while a character occupies it
//! --- To Do: Create derived classes of this for carrying and CPR
class ACE_AnimationHelperCompartment : GenericEntity
{
	[Attribute(defvalue: "false", desc: "Whether performer should always enter ragdoll when terminating the helper compartment")]
	protected bool m_bForceRagdollOnTermination;
	
	[RplProp(onRplName: "OnPerformerChanged")]
	protected RplId m_iPerformerID;
	protected SCR_ChimeraCharacter m_pPerformer;
	
	protected bool m_bInitDone = false;
	protected ref ScriptInvokerVoid m_OnTerminated;
	protected ref ScriptInvokerEntity m_OnPerformerChanged;

	protected static const int SEARCH_POS_RADIUS_M = 5; // Search radius for safe position for dropping performer
	protected static const float HELPER_DELETION_DELAY_MS = 1000; // Delay for helper to get deleted after release
	protected static const float TERMINATION_RETRY_DELAY_MS = 100; // Delay between attempts for moving performer out
	
	//------------------------------------------------------------------------------------------------
	//! Move performer into compartment and attach handlers
	void Init(SCR_ChimeraCharacter performer)
	{
		SCR_CompartmentAccessComponent compartmentAccess = SCR_CompartmentAccessComponent.Cast(performer.FindComponent(SCR_CompartmentAccessComponent));
		if (compartmentAccess)
		{
			// Already signal the access component that we are about to move into the helper compartment
			compartmentAccess.ACE_SetIsRequestingGettingIn(true);
			compartmentAccess.GetOnCompartmentEntered().Insert(OnCompartmentEntered);
		}
		
		m_pPerformer = performer;
		m_iPerformerID = Replication.FindItemId(performer);
		OnPerformerChanged();
		Replication.BumpMe();
	}
		
	//------------------------------------------------------------------------------------------------
	protected void OnCompartmentEntered(IEntity targetEntity, BaseCompartmentManagerComponent manager, int mgrID, int slotID, bool move)
	{
		SCR_CompartmentAccessComponent compartmentAccess = SCR_CompartmentAccessComponent.Cast(m_pPerformer.FindComponent(SCR_CompartmentAccessComponent));
		if (!compartmentAccess)
			return;
		
		compartmentAccess.GetOnCompartmentEntered().Remove(OnCompartmentEntered);
		AttachHandlers();
	}
	
	//------------------------------------------------------------------------------------------------
	//! Note that we do not need to handle OnPlayerDisconnected, since a disconnected occupant automatically
	//! triggers OnCompartmentLeft when they get deleted
	protected void AttachHandlers()
	{
		SCR_CharacterControllerComponent charController = SCR_CharacterControllerComponent.Cast(m_pPerformer.FindComponent(SCR_CharacterControllerComponent));
		if (charController)
			charController.m_OnLifeStateChanged.Insert(OnPerformerLifeStateChanged);
		
		SCR_CompartmentAccessComponent compartmentAccess = SCR_CompartmentAccessComponent.Cast(m_pPerformer.FindComponent(SCR_CompartmentAccessComponent));
		if (compartmentAccess)
			compartmentAccess.GetOnCompartmentLeft().Insert(OnCompartmentLeft);
		
		m_bInitDone = true;
	}
	
	//------------------------------------------------------------------------------------------------
	protected void DetachHandlers()
	{
		if (!m_pPerformer)
			return;
		
		SCR_CharacterControllerComponent charController = SCR_CharacterControllerComponent.Cast(m_pPerformer.FindComponent(SCR_CharacterControllerComponent));
		if (charController)
			charController.m_OnLifeStateChanged.Remove(OnPerformerLifeStateChanged);
		
		// Clean-up when carried has left the compartment
		SCR_CompartmentAccessComponent compartmentAccess = SCR_CompartmentAccessComponent.Cast(m_pPerformer.FindComponent(SCR_CompartmentAccessComponent));
		if (compartmentAccess)
			compartmentAccess.GetOnCompartmentLeft().Remove(OnCompartmentLeft);
	}
	
	//------------------------------------------------------------------------------------------------
	//! Terminates animation
	void Terminate()
	{
		if (!m_pPerformer)
		{
			OnCompartmentLeft();
			return;
		}
		
		SCR_CompartmentAccessComponent compartmentAccess = SCR_CompartmentAccessComponent.Cast(m_pPerformer.FindComponent(SCR_CompartmentAccessComponent));
		if (!compartmentAccess)
		{
			OnCompartmentLeft();
			return;
		}
		
		// Moving out can fail when the performer is about to move in or has only just done so, hence we retry until they have left
		GetGame().GetCallqueue().Remove(Terminate);
		GetGame().GetCallqueue().CallLater(Terminate, TERMINATION_RETRY_DELAY_MS);
		
		if (!m_bInitDone || compartmentAccess.ACE_IsGettingIn() || compartmentAccess.ACE_IsGettingOut())
			return;
		
		if (!m_bForceRagdollOnTermination && m_pPerformer.GetCharacterController().GetLifeState() == ECharacterLifeState.ALIVE)
			compartmentAccess.ACE_GetOutVehicle(EGetOutType.ANIMATED, -1, ECloseDoorAfterActions.INVALID, false);
		else
			EjectPerformer();
	}
	
	//------------------------------------------------------------------------------------------------
	//! Eject the performer out of the helper compartment
	protected void EjectPerformer()
	{
		if (!m_pPerformer)
			return;
		
		SCR_CompartmentAccessComponent compartmentAccess = SCR_CompartmentAccessComponent.Cast(m_pPerformer.FindComponent(SCR_CompartmentAccessComponent));
		if (!compartmentAccess)
			return;
				
		vector transform[4];
		GetWorldTransform(transform);
		compartmentAccess.ACE_MoveOutVehicle(transform, true);
		
		// Broadcast teleport on network
		RplComponent performerRpl = RplComponent.Cast(m_pPerformer.FindComponent(RplComponent));
		if (performerRpl)
			performerRpl.ForceNodeMovement(GetOrigin());
	}
	
	//------------------------------------------------------------------------------------------------
	//! Clean-up when the peformer has left the compartment
	protected void OnCompartmentLeft()
	{
		GetGame().GetCallqueue().Remove(Terminate);
		DetachHandlers();
		
		if (m_OnTerminated)
			m_OnTerminated.Invoke();
		
		// Deletion of helper has to be delayed or released players stay visibly prone for other players on dedicated
		GetGame().GetCallqueue().CallLater(SCR_EntityHelper.DeleteEntityAndChildren, HELPER_DELETION_DELAY_MS, false, this);
	}
	
	//------------------------------------------------------------------------------------------------
	//! Terminate when performer gets incapacitated or dies
	protected void OnPerformerLifeStateChanged(ECharacterLifeState previousLifeState, ECharacterLifeState newLifeState)
	{
		Terminate();
	}
	
	//------------------------------------------------------------------------------------------------
	protected void OnPerformerChanged()
	{
		m_pPerformer = SCR_ChimeraCharacter.Cast(Replication.FindItem(m_iPerformerID));
		if (!m_pPerformer)
			return;
		
		if (m_OnPerformerChanged)
			m_OnPerformerChanged.Invoke(m_pPerformer);
		
		RplComponent performerRpl = m_pPerformer.GetRplComponent();
		if (!performerRpl || !performerRpl.IsOwner())
			return;
		
		SCR_CompartmentAccessComponent compartmentAccess = SCR_CompartmentAccessComponent.Cast(m_pPerformer.FindComponent(SCR_CompartmentAccessComponent));
		if (!compartmentAccess)
			return;
		
		compartmentAccess.ACE_GetInVehicle(this);
	}
	
	//------------------------------------------------------------------------------------------------
	SCR_ChimeraCharacter GetPerformer()
	{
		return m_pPerformer;
	}
	
	//------------------------------------------------------------------------------------------------
	ScriptInvokerVoid GetOnTerminated()
	{
		if (!m_OnTerminated)
			m_OnTerminated = new ScriptInvokerVoid();
		
		return m_OnTerminated;
	}
	
	//------------------------------------------------------------------------------------------------
	//! Invoked with the performer once it is known on this machine
	ScriptInvokerEntity GetOnPerformerChanged()
	{
		if (!m_OnPerformerChanged)
			m_OnPerformerChanged = new ScriptInvokerEntity();
		
		return m_OnPerformerChanged;
	}
}
