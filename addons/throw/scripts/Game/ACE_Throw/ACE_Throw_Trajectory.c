//------------------------------------------------------------------------------------------------
class ACE_Throw_Trajectory
{
	static const float STOCK_SPEED = 30;
	protected static const float STEP = 1.0 / 60.0;

	//------------------------------------------------------------------------------------------------
	//! Use the character's aim for both preview and release. Head look and camera return are independent.
	static vector Direction(ChimeraCharacter character, bool underhand, float drop)
	{
		CharacterControllerComponent controller = character.GetCharacterController();
		CharacterInputContext input = controller.GetInputContext();
		if (input)
		{
			vector angles = input.GetAimingAngles() * Math.RAD2DEG;
			return WithLift(angles.AnglesToVector(), underhand, drop);
		}

		AimingComponent aim = controller.GetAimingComponent();
		if (aim)
			return WithLift(aim.GetAimingDirectionWorld(), underhand, drop);

		return WithLift(character.VectorToParent("0 0 1"), underhand, drop);
	}

	//------------------------------------------------------------------------------------------------
	static vector WithLift(vector forward, bool underhand, float drop)
	{
		// VectorToAngles wraps downward pitch into the 270..360 degree range.
		vector aim = forward.VectorToAngles().MapAngles();
		if (!underhand)
			return forward;

		aim[1] = Math.Clamp(aim[1] - drop, -89, 89);
		return aim.AnglesToVector();
	}

	//------------------------------------------------------------------------------------------------
	static vector Origin(ChimeraCharacter character, IEntity grenade, vector direction, bool underhand)
	{
		vector forward = Vector(direction[0], 0, direction[2]);
		forward.Normalize();
		vector right = Vector(forward[2], 0, -forward[0]);
		vector release;
		if (underhand)
		{
			vector feet = character.GetOrigin();
			float height = Math.Clamp((character.EyePosition()[1] - feet[1]) * 0.59, 0.22, 1.05);
			release = feet + Vector(0, height, 0) + right * 0.30 + forward * 0.12;
		}
		else
		{
			// At button-up the hand is still behind the head. Estimate the stock M67 release pose.
			release = grenade.GetOrigin() + direction * 1.07 - right * 0.15 + Vector(0, 0.31, 0);
		}

		// A wall between the hand and the intended release must stop the offset.
		TraceSphere sweep = new TraceSphere();
		sweep.Radius = 0.06;
		sweep.Exclude = character;
		sweep.Flags = TraceFlags.ENTS | TraceFlags.WORLD;
		sweep.LayerMask = EPhysicsLayerDefs.Projectile;
		sweep.Start = grenade.GetOrigin();
		sweep.End = release;
		float fraction = Math.Clamp(character.GetWorld().TraceMove(sweep, null), 0, 1);
		return sweep.Start + (sweep.End - sweep.Start) * fraction;
	}

	//------------------------------------------------------------------------------------------------
	//! The weapon manager converges the release onto an eye-relative target before scaling speed.
	static vector PreviewVelocity(ChimeraCharacter character, vector origin, vector direction, float scale)
	{
		vector path = (character.EyePosition() - origin) + direction * STOCK_SPEED;
		path.Normalize();
		return path * (STOCK_SPEED * scale);
	}

	//------------------------------------------------------------------------------------------------
	//! First contact only. The engine's projectile predictor requires projectile debugging.
	static void Draw(IEntity character, vector origin, vector velocity, ACE_Throw_Settings settings, bool live)
	{
		TraceSphere trace = new TraceSphere();
		trace.Flags = TraceFlags.ENTS | TraceFlags.WORLD | TraceFlags.OCEAN;
		trace.LayerMask = EPhysicsLayerDefs.Projectile;
		trace.Exclude = character;
		trace.Radius = 0.045;

		vector points[101];
		points[0] = origin;
		vector position = points[0];
		vector gravity = PhysicsWorld.GetGravity(GetGame().GetWorldEntity());
		BaseWorld world = character.GetWorld();
		int count = 1;
		bool hit;
		for (int i = 1; i <= 100; i++)
		{
			trace.Start = position;
			// Approximate quadratic drag measured on the stock M67.
			for (int j = 0; j < 3; j++)
			{
				velocity += (gravity - velocity * (0.025 * velocity.Length())) * STEP;
				position += velocity * STEP;
			}

			trace.End = position;
			float fraction = world.TraceMove(trace, null);
			if (fraction < 1)
			{
				position = trace.Start + (trace.End - trace.Start) * fraction;
				hit = true;
			}

			points[count++] = position;
			if (hit)
				break;
		}

		int color = settings.m_PreviewColor.PackToInt();
		if (live)
			color = settings.m_LiveColor.PackToInt();

		ShapeFlags flags = ShapeFlags.ONCE | ShapeFlags.NOZWRITE;
		if (settings.m_bShowTrajectory)
			Shape.CreateLines(color, flags, points, count, settings.m_fLineThickness);

		if (hit && settings.m_bShowLandingDot)
			Shape.CreateSphere(color, flags | ShapeFlags.NOOUTLINE, position, settings.m_fDotRadius);
	}
}
