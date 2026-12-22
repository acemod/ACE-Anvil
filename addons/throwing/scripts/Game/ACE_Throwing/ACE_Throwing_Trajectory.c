//------------------------------------------------------------------------------------------------
class ACE_Throwing_Trajectory
{
	static const float STOCK_SPEED = 30;
	protected static const int FADE_STEPS = 16;
	protected static const int MAX_POINTS = 101 + FADE_STEPS + 1;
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
	//! Raise the arc without buying extra range. Solve for the same first contact on level ground.
	static vector Lob(ChimeraCharacter character, vector direction, float lift, inout float scale)
	{
		vector angles = direction.VectorToAngles().MapAngles();
		// Preserve deliberate steep throws and avoid folding the aim back over the player.
		lift *= Math.Clamp((40 - Math.AbsFloat(angles[1])) / 34, 0, 1);
		if (lift <= 0)
			return direction;

		float eyeHeight = character.EyePosition()[1] - character.GetOrigin()[1];
		float height = UnderhandHeight(eyeHeight);
		vector acceleration = PhysicsWorld.GetGravity(GetGame().GetWorldEntity());
		float gravity = -acceleration[1];
		if (gravity <= 0 || scale <= 0)
			return direction;

		// Account for the weapon manager's eye-relative target before comparing slopes.
		vector targetOffset = Vector(0, eyeHeight - height, 0);
		vector oldPath = direction * STOCK_SPEED + targetOffset;
		oldPath.Normalize();
		float speed = STOCK_SPEED * scale;
		float vertical = speed * oldPath[1];
		float time = (vertical + Math.Sqrt(vertical * vertical + 2 * gravity * height)) / gravity;
		float range = speed * Math.Sqrt(1 - oldPath[1] * oldPath[1]) * time;

		angles[1] = angles[1] + lift;
		vector raised = angles.AnglesToVector();
		vector newPath = raised * STOCK_SPEED + targetOffset;
		newPath.Normalize();
		float horizontal = Math.Sqrt(1 - newPath[1] * newPath[1]);
		float travel = range / horizontal;
		float fall = height + travel * newPath[1];
		if (fall <= 0)
			return direction;

		scale = Math.Clamp(travel * Math.Sqrt(gravity / (2 * fall)) / STOCK_SPEED, 0.1, scale);
		return raised;
	}

	//------------------------------------------------------------------------------------------------
	protected static float UnderhandHeight(float eyeHeight)
	{
		return Math.Clamp(eyeHeight * 0.59, 0.22, 1.05);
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
			float height = UnderhandHeight(character.EyePosition()[1] - feet[1]);
			release = feet + Vector(0, height, 0) + right * 0.30 + forward * 0.12;
		}
		else
		{
			// Estimate the palm at the top of the overhand stroke from the held pose.
			release = grenade.GetOrigin() + direction * 0.61 - right * 0.15 + Vector(0, 0.31, 0);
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
	//! Render a translucent strip with constant pixel width. Native translucent debug lines can crash on steep arcs.
	protected static void DrawLine(BaseWorld world, vector points[MAX_POINTS], int count, int fadeStart, float width, Color lineColor, ShapeFlags flags)
	{
		vector camera[4];
		world.GetCurrentCamera(camera);
		WorkspaceWidget workspace = GetGame().GetWorkspace();
		vector center = camera[3] + camera[2];
		vector screenCenter = workspace.ProjWorldToScreenNative(center, world);
		vector screenRight = workspace.ProjWorldToScreenNative(center + camera[0], world);
		float pixels = screenRight[0] - screenCenter[0];
		if (pixels <= 0)
			return;

		float halfWidth = width * 0.5 / pixels;
		int color = lineColor.PackToInt();
		vector vertices[600];
		flags |= ShapeFlags.DOUBLESIDE | ShapeFlags.NOOUTLINE;

		vector left, right;
		int n;
		for (int i = 0; i < count; i++)
		{
			vector view = points[i] - camera[3];
			vector tangent = points[Math.MinInt(i + 1, count - 1)] - points[Math.MaxInt(i - 1, 0)];
			vector side = SCR_Math3D.Cross(view, tangent);
			side.Normalize();
			side *= halfWidth * Math.Max(0, vector.Dot(view, camera[2]));

			vector nextLeft = points[i] - side;
			vector nextRight = points[i] + side;
			if (i > 0)
			{
				vertices[n++] = left;
				vertices[n++] = right;
				vertices[n++] = nextLeft;
				vertices[n++] = right;
				vertices[n++] = nextRight;
				vertices[n++] = nextLeft;

				// Batch the solid section, then shade each short strip by its midpoint.
				if (i == fadeStart)
				{
					Shape.CreateTris(color, flags, vertices, n / 3);
					n = 0;
				}
				else if (i > fadeStart)
				{
					float opacity = 1.0 - (i - fadeStart - 0.5) / FADE_STEPS;
					int alpha = Math.Round(255 * lineColor.A() * opacity);
					Shape.CreateTris((color & 0x00FFFFFF) | (alpha << 24), flags, vertices, n / 3);
					n = 0;
				}
			}

			left = nextLeft;
			right = nextRight;
		}

		if (n > 0)
			Shape.CreateTris(color, flags, vertices, n / 3);
	}

	//------------------------------------------------------------------------------------------------
	//! Sample the last fifth at equal distances even when one physics step spans the fade.
	protected static int AddFade(inout vector points[MAX_POINTS], int count, float distance)
	{
		vector tail[FADE_STEPS + 1];
		int end = count - 1;
		float travelled;
		for (int step = 0; step <= FADE_STEPS; step++)
		{
			float target = distance * 0.2 * step / FADE_STEPS;
			while (end > 0)
			{
				float length = vector.Distance(points[end], points[end - 1]);
				if (length > 0 && travelled + length >= target)
				{
					tail[step] = vector.Lerp(points[end], points[end - 1], (target - travelled) / length);
					break;
				}

				travelled += length;
				end--;
			}
		}

		for (int index = 0; index <= FADE_STEPS; index++)
			points[end + index] = tail[FADE_STEPS - index];

		return end;
	}

	//------------------------------------------------------------------------------------------------
	//! First contact only. The engine's projectile predictor requires projectile debugging.
	static void Draw(IEntity character, vector origin, vector velocity, ACE_Throwing_Settings settings, bool live)
	{
		TraceSphere trace = new TraceSphere();
		trace.Flags = TraceFlags.ENTS | TraceFlags.WORLD | TraceFlags.OCEAN;
		trace.LayerMask = EPhysicsLayerDefs.Projectile;
		trace.Exclude = character;
		trace.Radius = 0.045;

		vector points[MAX_POINTS];
		points[0] = origin;
		vector position = points[0];
		vector gravity = PhysicsWorld.GetGravity(GetGame().GetWorldEntity());
		BaseWorld world = character.GetWorld();
		int count = 1;
		int fadeStart = MAX_POINTS;
		float distance;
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

			if (settings.m_bShortGuide)
			{
				float length = vector.Distance(trace.Start, position);
				float remaining = settings.m_fShortGuideDistance - distance;
				if (length >= remaining && length > 0)
				{
					points[count++] = vector.Lerp(trace.Start, position, remaining / length);
					distance = settings.m_fShortGuideDistance;
					break;
				}

				distance += length;
			}

			points[count++] = position;
			if (hit)
				break;
		}

		Color color = settings.m_PreviewColor;
		if (live)
			color = settings.m_LiveColor;

		if (settings.m_bShortGuide)
		{
			if (distance <= 0)
				return;

			fadeStart = AddFade(points, count, distance);
			count = fadeStart + FADE_STEPS + 1;
		}

		ShapeFlags flags = ShapeFlags.ONCE | ShapeFlags.NOZWRITE | ShapeFlags.TRANSP;
		if (settings.m_bShortGuide || settings.m_bShowTrajectory)
			DrawLine(world, points, count, fadeStart, settings.m_fLineThickness, color, flags);

		if (hit && !settings.m_bShortGuide && settings.m_bShowLandingDot)
			Shape.CreateSphere(color.PackToInt(), flags | ShapeFlags.NOOUTLINE, position, settings.m_fDotRadius);
	}
}
