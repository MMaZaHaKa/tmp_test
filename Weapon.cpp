#include "common.h"

#include "Weapon.h"
#include "AnimBlendAssociation.h"
#include "AudioManager.h"
#include "BulletInfo.h"
#include "Camera.h"
#include "Coronas.h"
#include "DMAudio.h"
#include "Explosion.h"
#include "General.h"
#include "Glass.h"
#include "Heli.h"
#include "ModelIndices.h"
#include "Object.h"
#include "Pad.h"
#include "Particle.h"
#include "Ped.h"
#include "PointLights.h"
#include "Pools.h"
#include "ProjectileInfo.h"
#include "RpAnimBlend.h"
#include "ShotInfo.h"
#include "SpecialFX.h"
#include "Stats.h"
#include "TempColModels.h"
#include "Timer.h"
#include "Automobile.h"
#include "Boat.h"
#include "WaterLevel.h"
#include "WeaponInfo.h"
#include "World.h"
#include "SurfaceTable.h"
#include "WeaponEffects.h"
#include "Bike.h"
#include "Glass.h"
#include "Sprite.h"
#include "Pickups.h"
#include "Leeds.h"
#include "Streaming.h"
#ifdef GTA_NETWORK
#include "MultiGame.h"
#include "multiplayer/elements/sVehicle.h"
#endif
#include "SaveBuf.h"

float fReloadAnimSampleFraction[5] = { 0.5f, 0.7f, 0.75f, 0.75f, 0.7f };
float fSeaSparrowAimingAngle = 10.0f;
float fHunterAimingAngle = 30.0f;
float fPlayerAimScaleDist = 5.0f;
float fPlayerAimScale = 2.5f;

bool CWeapon::bPhotographHasBeenTaken;

#ifdef SECUROM
int32 sniperPirateCheck = 0x00797743; // 'Cwy\0' ???
#endif

#ifdef FREE_CAM
/*static*/ bool
Find3rdPersonCamTargetVectorFromCachedVectors(float dist, CVector pos, CVector& source, CVector& target, CVector camSource, CVector camFront, CVector camUp)
{
    if (CPad::GetPad(0)->GetLookBehindForPed())
    {
        source = pos;
        target = dist * FindPlayerPed()->GetForward() + source;
        return false;
    }
    else
    {
        float angleX = DEGTORAD((TheCamera.m_f3rdPersonCHairMultX - 0.5f) * 1.8f * 0.5f * TheCamera.Cams[TheCamera.ActiveCam].FOV * CDraw::GetAspectRatio());
        float angleY = DEGTORAD((0.5f - TheCamera.m_f3rdPersonCHairMultY) * 1.8f * 0.5f * TheCamera.Cams[TheCamera.ActiveCam].FOV);
        source = camSource;
        target = camFront;
        target += camUp * Tan(angleY);
        target += CrossProduct(camFront, camUp) * Tan(angleX);
        target.Normalise();
        source += DotProduct(pos - source, target) * target;
        target = dist * target + source;
        return true;
    }
}
#endif

// VCS: done
CWeaponInfo* CWeapon::GetInfo()
{
    CWeaponInfo* info = CWeaponInfo::GetWeaponInfo(m_eWeaponType);
    ASSERT(info != nil);
    return info;
}

// VCS: done
CWeapon::CWeapon(eWeaponType type, int32 ammo)
{
    field_0 = 0;
    m_eWeaponType = type;
    m_eWeaponState = WEAPONSTATE_READY;
    m_nAmmoTotal = Min(ammo, 99999);
    m_nAmmoInClip = 0;
    Reload();
    m_nTimer = 0;
    m_bAddRotOffset = false;
}

// VCS: done
void CWeapon::InitialiseWeapons(void)
{
    CWeaponInfo::Initialise(); // not in vcs because of DTZ assets
    CShotInfo::Initialise();
    CExplosion::Initialise();
    CProjectileInfo::Initialise();
    CBulletInfo::Initialise();
    bPhotographHasBeenTaken = false;
}

void CWeapon::ShutdownWeapons(void)
{
    CWeaponInfo::Shutdown();
    CShotInfo::Shutdown();
    CExplosion::Shutdown();
    CProjectileInfo::Shutdown();
    CBulletInfo::Shutdown();
}

void CWeapon::UpdateWeapons(void)
{
    CShotInfo::Update();
    CExplosion::Update();
    CProjectileInfo::Update();
    CBulletInfo::Update();
}

// VCS: done
void CWeapon::Initialise(eWeaponType type, int32 ammo)
{
    if (type < WEAPONTYPE_UNARMED || type >= NUM_WEAPONTYPES)
    {
        type = WEAPONTYPE_UNARMED;
        ammo = 0;
    }

    field_0 = 0;
    m_eWeaponType = type;
    m_eWeaponState = WEAPONSTATE_READY;
    m_nAmmoTotal = Min(ammo, 99999);
    m_nAmmoInClip = 0;
    Reload();
    m_nTimer = 0;

    int32 modelId = CWeaponInfo::GetWeaponInfo(m_eWeaponType)->m_nModelId;
    int32 model2Id = CWeaponInfo::GetWeaponInfo(m_eWeaponType)->m_nModel2Id;

    if (modelId != -1)
        CModelInfo::GetModelInfo(modelId)->AddRef();
    if (model2Id != -1)
        CModelInfo::GetModelInfo(model2Id)->AddRef();
}

// VCS: done
void CWeapon::Shutdown()
{
    int32 modelId = CWeaponInfo::GetWeaponInfo(m_eWeaponType)->m_nModelId;
    if (modelId != -1)
        CModelInfo::GetModelInfo(modelId)->RemoveRef();

    int32 model2Id = CWeaponInfo::GetWeaponInfo(m_eWeaponType)->m_nModel2Id;
    if (model2Id != -1)
        CModelInfo::GetModelInfo(model2Id)->RemoveRef();

    m_eWeaponType = WEAPONTYPE_UNARMED;
    m_eWeaponState = WEAPONSTATE_READY;
    m_nAmmoInClip = 0;
    m_nAmmoTotal = 0;
    m_nTimer = 0;
}

// VCS: done
bool CWeapon::Fire(CEntity* shooter, CVector* fireSource)
{
    ASSERT(shooter != nil);

    CVector fireOffset(0.0f, 0.0f, 0.6f);
    CVector* source = fireSource;
#ifdef FIX_BUGS
    static CVector shooterSource;
#else
    CVector shooterSource;
#endif

    if (shooter && shooter->IsPed())
    {
        // WEAPONTYPE_GRENADE
        // WEAPONTYPE_DETONATOR_GRENADE
        // WEAPONTYPE_LANDMINE
        // WEAPONTYPE_SEAMINE
        // WEAPONTYPE_TEARGAS
        // WEAPONTYPE_MOLOTOV
        // WEAPONTYPE_ROCKET
        if (m_eWeaponType >= WEAPONTYPE_GRENADE && m_eWeaponType <= WEAPONTYPE_ROCKET)
        {
            ((CPed*)shooter)->b1DB_40 = false;
        }
    }

    if (m_eWeaponType == WEAPONTYPE_BINOCULARS)
        return false;

    if (!fireSource)
    {
        shooterSource = shooter->GetMatrix() * fireOffset;
        source = &shooterSource;
    }

    if (shooter && shooter->IsPed() && ((CPed*)shooter)->m_pMyVehicle)
    {
        *source += ((CPed*)shooter)->m_pMyVehicle->m_vecMoveSpeed * CTimer::GetTimeStep();
    }

    if (m_bAddRotOffset)
    {
        float angle = shooter->GetForward().Heading();
        (*source).x += -Sin(angle) * 0.15f;
        (*source).y += Cos(angle) * 0.15f;
    }

    if (m_eWeaponState != WEAPONSTATE_READY && m_eWeaponState != WEAPONSTATE_FIRING)
        return false;

    if (shooter && shooter->IsPed())
    {
        CPed* shooterPed = (CPed*)shooter;
        if (shooterPed->m_pPointGunAt && shooterPed->m_pPointGunAt->IsPed())
            ((CPed*)shooterPed->m_pPointGunAt)->ReactOnPlayerDamageByGang(shooterPed);
    }

    bool fired = false;
    bool addFireRateAsDelay = true;

    if (GetInfo()->m_eWeaponFire != WEAPON_FIRE_MELEE)
    {
        if (m_nAmmoInClip <= 0)
        {
            if (m_nAmmoTotal <= 0 || m_eWeaponState == WEAPONSTATE_RELOADING)
                return false;

            Reload();
        }

        switch (m_eWeaponType)
        {
            case WEAPONTYPE_GRENADE:
            case WEAPONTYPE_DETONATOR_GRENADE:
            case WEAPONTYPE_TEARGAS:
            case WEAPONTYPE_MOLOTOV:
            {
                if (shooter == FindPlayerPed())
                {
                    fired = FireProjectile(shooter, source, ((CPlayerPed*)shooter)->m_fAttackButtonCounter * 0.0375f);
                }
                else if (shooter->IsPed() && ((CPed*)shooter)->GetSeekTarget() != nil)
                {
                    float distToTarget = (shooter->GetPosition() - ((CPed*)shooter)->GetSeekTarget()->GetPosition()).Magnitude();
                    float power = Clamp((distToTarget - 10.0f) * 0.02f, 0.2f, 1.0f);

                    fired = FireProjectile(shooter, source, power);
                }
                else
                    fired = FireProjectile(shooter, source, 0.3f);

                if (m_eWeaponType == WEAPONTYPE_DETONATOR_GRENADE)
                {
                    ((CPed*)shooter)->GiveWeapon(WEAPONTYPE_DETONATOR, 1, true);
                    ((CPed*)shooter)->GetWeapon(((CPed*)shooter)->GetWeaponSlot(WEAPONTYPE_DETONATOR)).m_eWeaponState = WEAPONSTATE_READY;
                    ((CPed*)shooter)->SetCurrentWeapon(WEAPONTYPE_DETONATOR);
                }
                break;
            }

            case  WEAPONTYPE_LANDMINE:
            {
                fired = FireProjectile(shooter, source, 0.1f);
                break;
            }

            case WEAPONTYPE_COLT45:
            case WEAPONTYPE_PYTHON:
            case WEAPONTYPE_TEC9:
            case WEAPONTYPE_UZI:
            case WEAPONTYPE_SILENCED_INGRAM:
            case WEAPONTYPE_MP5:
            case WEAPONTYPE_M4:
            case WEAPONTYPE_RUGER:
            case WEAPONTYPE_M60:
            case WEAPONTYPE_MINIGUN:
            case WEAPONTYPE_HELICANNON:
            {
                if ((TheCamera.PlayerWeaponMode.Mode == CCam::MODE_HELICANNON_1STPERSON || TheCamera.PlayerWeaponMode.Mode == CCam::MODE_M16_1STPERSON) &&
                    shooter == FindPlayerPed())
                {
                    addFireRateAsDelay = true;
                    fired = FireM16_1stPerson(shooter);
                }
                else
                {
                    if (!shooter->IsPed()) {
                        fired = FireInstantHit(shooter, source, nil, nil);
                    }
                    else
                    {
                        CPed* shooterPed = (CPed*)shooter;

                        bool bOldUsesCollision = false;
                        if (shooterPed->bIsDoingDriveby && shooterPed->m_pMyVehicle)
                        {
                            bOldUsesCollision = shooterPed->m_pMyVehicle->bUsesCollision;
                            shooterPed->m_pMyVehicle->bUsesCollision = false;
                        }

                        fired = FireInstantHit(shooter, source, nil, nil);

                        if (shooterPed->bIsDoingDriveby && shooterPed->m_pMyVehicle)
                            shooterPed->m_pMyVehicle->bUsesCollision = bOldUsesCollision;
                    }

                    addFireRateAsDelay = false;
                }
                break;
            }

            case WEAPONTYPE_SHOTGUN:
            case WEAPONTYPE_SPAS12_SHOTGUN:
            case WEAPONTYPE_STUBBY_SHOTGUN:
            {
                addFireRateAsDelay = true;
                fired = FireShotgun(shooter, source);

                break;
            }

            case WEAPONTYPE_SNIPERRIFLE:
            case WEAPONTYPE_LASERSCOPE:
            {
                if (shooter == FindPlayerPed())
                    fired = FireSniper(shooter);
                else
                    fired = FireInstantHit(shooter, source, nil, nil);

                break;
            }

            case WEAPONTYPE_ROCKETLAUNCHER:
            {
                if (shooter->IsPed() && ((CPed*)shooter)->GetSeekTarget() != nil)
                {
                    float distToTarget = (shooter->GetPosition() - ((CPed*)shooter)->GetSeekTarget()->GetPosition()).Magnitude();

                    if (distToTarget > 8.0f || ((CPed*)shooter)->IsPlayer())
                        fired = FireProjectile(shooter, source, 0.0f);
                    else
                        fired = false;
                }
                else
                    fired = FireProjectile(shooter, source, 0.0f);

                break;
            }

            case WEAPONTYPE_FLAMETHROWER:
            {
                fired = FireAreaEffect(shooter, source);

                break;
            }

            case WEAPONTYPE_DETONATOR:
            {
                CWorld::UseDetonator(shooter);
                m_nAmmoInClip = 1;
                m_nAmmoTotal = 1;
                fired = true;

                break;
            }

            case WEAPONTYPE_CAMERA:
            {
                fired = TakePhotograph(shooter);
                assert(shooter->IsPed());
                ((CPed*)shooter)->ClearAttack();
                break;
            }

            default:
            {
                assert(false && "Unknown weapon type, Weapon.cpp");
                debug("Unknown weapon type, Weapon.cpp");
                break;
            }
        }

        if (fired)
        {
            bool isPlayer = false;

            if (shooter->IsPed())
            {
                CPed* shooterPed = (CPed*)shooter;

                if (m_eWeaponType != WEAPONTYPE_CAMERA)
                {
                    shooterPed->bIsShooting = true;

                    if (shooterPed->IsPlayer())
                        isPlayer = true;
                }

                DMAudio.PlayOneShot(shooterPed->m_audioEntityId, SOUND_WEAPON_SHOT_FIRED, 0.0f);

                if (isPlayer && shooterPed->GetSeekTarget() && shooterPed->GetSeekTarget()->IsPed())
                    shooterPed->Say(SOUND_PED_ON_FIRE);
            }

            switch (m_eWeaponType)
            {
                case WEAPONTYPE_COLT45:
                case WEAPONTYPE_PYTHON:
                case WEAPONTYPE_SHOTGUN:
                case WEAPONTYPE_SPAS12_SHOTGUN:
                case WEAPONTYPE_STUBBY_SHOTGUN:
                case WEAPONTYPE_TEC9:
                case WEAPONTYPE_UZI:
                case WEAPONTYPE_SILENCED_INGRAM:
                case WEAPONTYPE_MP5:
                case WEAPONTYPE_M4:
                case WEAPONTYPE_RUGER:
                case WEAPONTYPE_SNIPERRIFLE:
                case WEAPONTYPE_LASERSCOPE:
                case WEAPONTYPE_M60:
                case WEAPONTYPE_MINIGUN:
                    if (shooter == FindPlayerPed())
                        CStats::RoundsFiredByPlayer++;
                    break;

                case WEAPONTYPE_GRENADE:
                case WEAPONTYPE_DETONATOR_GRENADE:
                case WEAPONTYPE_LANDMINE:
                case WEAPONTYPE_SEAMINE:
                case WEAPONTYPE_MOLOTOV:
                case WEAPONTYPE_ROCKET:
                case WEAPONTYPE_ROCKETLAUNCHER:
                case WEAPONTYPE_DETONATOR:
                case WEAPONTYPE_HELICANNON:
                    CStats::KgsOfExplosivesUsed++;
                    break;
            }


            if (m_nAmmoInClip > 0)
                m_nAmmoInClip--;

#ifdef GTA_NETWORK
            if (m_nAmmoTotal > 0 && (m_nAmmoTotal < 25000 || isPlayer) && (gIsMultiplayerGame || !isPlayer || CStats::GetPercentageProgress() < 100.0f || m_eWeaponType == WEAPONTYPE_DETONATOR))
#else
            if (m_nAmmoTotal > 0 && (m_nAmmoTotal < 25000 || isPlayer) && (!isPlayer || CStats::GetPercentageProgress() < 100.0f || m_eWeaponType == WEAPONTYPE_DETONATOR))
#endif
                m_nAmmoTotal--;

            if (m_eWeaponState == WEAPONSTATE_READY && m_eWeaponType == WEAPONTYPE_FLAMETHROWER)
                DMAudio.PlayOneShot(((CPhysical*)shooter)->m_audioEntityId, SOUND_WEAPON_FLAMETHROWER_FIRE, 0.0f);

            m_eWeaponState = WEAPONSTATE_FIRING;

            if (m_nAmmoInClip == 0)
            {
                if (m_nAmmoTotal == 0)
                {
                    if (TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_CAMERA)
                        CPad::GetPad(0)->Clear(false);

                    return true;
                }

                m_eWeaponState = WEAPONSTATE_RELOADING;
                m_nTimer = CTimer::GetTimeInMilliseconds() + GetInfo()->m_nReload;

                if (shooter == FindPlayerPed())
                {
                    if (CWorld::Players[CWorld::PlayerInFocus].m_bFastReload)
                        m_nTimer = CTimer::GetTimeInMilliseconds() + GetInfo()->m_nReload / 4;
                }

                return true;
            }

            if (addFireRateAsDelay)
                m_nTimer = CTimer::GetTimeInMilliseconds() + GetInfo()->m_nFiringRate;
            else
                m_nTimer = CTimer::GetTimeInMilliseconds();
        }
    }
    else
    {
        if (m_eWeaponState != WEAPONSTATE_FIRING)
        {
            m_nTimer = CTimer::GetTimeInMilliseconds() + GetInfo()->m_nReload;
            m_eWeaponState = WEAPONSTATE_FIRING;

            if (shooter->IsPed() && m_eWeaponType != WEAPONTYPE_CHAINSAW)
            {
                DMAudio.PlayOneShot(((CPed*)shooter)->m_audioEntityId, SOUND_MELEE_ATTACK_START, m_eWeaponType << 8);
            }
        }

        fired = FireMelee(shooter, *source);
    }

    if (m_eWeaponType == WEAPONTYPE_UNARMED || m_eWeaponType == WEAPONTYPE_BASEBALLBAT)
        return true;
    else
        return fired;
}

// VCS: done
bool CWeapon::FireFromCar(CVehicle* shooter, bool left, bool right)
{
    ASSERT(shooter != nil);

    if (m_eWeaponState != WEAPONSTATE_READY && m_eWeaponState != WEAPONSTATE_FIRING)
        return false;

    if (m_nAmmoInClip <= 0)
        return false;

    if (!FireInstantHitFromCar(shooter, left, right))
        return true;

    if (shooter)
    {
        // TODO?: bmx player driveby + phil cholo driveby sound (bmx vcs no process soundshoot, firesound from driver)
        if (shooter->pDriver) // any passenger as driver sound?
            DMAudio.PlayOneShot(shooter->pDriver->m_audioEntityId, SOUND_WEAPON_SHOT_FIRED, 0.0f);
        else
            DMAudio.PlayOneShot(shooter->m_audioEntityId, SOUND_WEAPON_SHOT_FIRED, 0.0f);
    }

    if (shooter && shooter->pDriver && shooter->pDriver == FindPlayerPed())
        ++CStats::RoundsFiredByPlayer;

    if (m_nAmmoInClip > 0)
        m_nAmmoInClip--;

    if (m_nAmmoTotal < 25000 && m_nAmmoTotal > 0 &&
#ifdef GTA_NETWORK
        (gIsMultiplayerGame ||
#else
        (
#endif
            !shooter ||
            shooter->GetStatus() != STATUS_PLAYER ||
            CStats::GetPercentageProgress() < 100.0f))
    {
        m_nAmmoTotal--;
    }

    m_eWeaponState = WEAPONSTATE_FIRING;

    if (m_nAmmoInClip > 0)
    {
        m_nTimer = CTimer::GetTimeInMilliseconds() + GetInfo()->m_nFiringRate;
        return true;
    }

    if (m_nAmmoTotal == 0)
        return true;

    m_eWeaponState = WEAPONSTATE_RELOADING;
    m_nTimer = CTimer::GetTimeInMilliseconds() + GetInfo()->m_nReload;

    return true;
}

bool CWeapon::FireMelee(CEntity* shooter, CVector& fireSource)
{
    ASSERT(shooter != nil);
    ASSERT(shooter->IsPed());

    CPed* shooterPed = (CPed*)shooter;

    CWeaponInfo* info = GetInfo();

    bool anim2Playing = false;

    if (CPed::GetFireAnimGround(info, false) != (AnimationId)0)
    {
        if (RpAnimBlendClumpGetAssociation(shooterPed->GetClump(), CPed::GetFireAnimGround(info, false)))
            anim2Playing = true;
    }

    if (shooterPed == FindPlayerPed())
    {
        if (m_eWeaponType == WEAPONTYPE_GOLFCLUB
            || m_eWeaponType == WEAPONTYPE_NIGHTSTICK
            || m_eWeaponType == WEAPONTYPE_BASEBALLBAT
            || m_eWeaponType == WEAPONTYPE_HAMMER
            || m_eWeaponType == WEAPONTYPE_CLEAVER
            || m_eWeaponType == WEAPONTYPE_MACHETE
            || m_eWeaponType == WEAPONTYPE_KATANA
            || m_eWeaponType == WEAPONTYPE_CHAINSAW)
        {
            CGlass::BreakGlassPhysically(fireSource, info->m_fRadius);

            if (m_eWeaponType == WEAPONTYPE_CHAINSAW)
                CEventList::RegisterEvent(EVENT_GUNSHOT, EVENT_ENTITY_PED, FindPlayerPed(), FindPlayerPed(), 1000);
        }
    }

    int32 damageEntityRegistered = 0;
    bool bQuadDamage = false;

    if (shooterPed == FindPlayerPed() && FindPlayerPed()->HasQuadDamage())
        bQuadDamage = true;

#ifdef GTA_NETWORK
    int32 totalNear = shooterPed->m_numNearPeds + shooterPed->m_numNearPedsMG;
#else
    int32 totalNear = shooterPed->m_numNearPeds;
#endif

    for (int32 i = 0; i < totalNear; i++)
    {
        CPed* victimPed = nil;
        CEntity* victimEnt = nil;
#ifdef GTA_NETWORK
        ePedType victimPedType;
        PedState victimPedState;
        sPed* mgPed = nil;
        float damage = info->m_nDamage;

        if (i < shooterPed->m_numNearPeds)
        {
            victimPed = shooterPed->m_nearPeds[i];
            victimEnt = victimPed;
            victimPedType = victimPed->m_nPedType;
            victimPedState = victimPed->m_nPedState;
        }
        else
        {
            int32 mgIndex = i - shooterPed->m_numNearPeds;
            mgPed = shooterPed->m_nearPedsMG[mgIndex];
            victimEnt = mgPed->GetPhysical();
            victimPedType = (ePedType)mgPed->GetSync().ped->m_nPedType;
            victimPedState = (PedState)mgPed->GetSync().ped->m_nPedState;
        }
        ASSERT(victimPed != nil || gIsMultiplayerGame);
#else
        victimPed = shooterPed->m_nearPeds[i];
        victimEnt = victimPed;
        ePedType  victimPedType = victimPed->m_nPedType;
        PedState victimPedState = victimPed->m_nPedState;
        ASSERT(victimPed != nil);
#endif // GTA_NETWORK


        if (!victimPed || (victimPedType != shooterPed->m_nPedType || victimPed == shooterPed->GetSeekTarget()) &&
            victimPed != shooterPed->m_leader || !(CGeneral::GetRandomNumber() & 31))
        {
            if (shooterPed->IsGangMember() && victimPed && !victimPed->CanBeDamagedByThisGangMember(shooterPed))
                continue;

            bool collided = false;
            if (victimPedState == PED_DRIVING && (m_eWeaponType == WEAPONTYPE_UNARMED || m_eWeaponType == WEAPONTYPE_BRASSKNUCKLE || info->IsFlagSet(WEAPONFLAG_FIGHTMODE)))
                continue;

            float victimPedRadius = victimEnt ? victimEnt->GetBoundRadius() + info->m_fRadius : info->m_fRadius;
            if (victimEnt && (victimEnt->bUsesCollision || victimPedState == PED_DEAD || victimPedState == PED_DRIVING))
            {
                CVector victimPedPos = victimPed->GetPosition();
                if (SQR(victimPedRadius) > (victimPedPos - fireSource).MagnitudeSqr())
                {
                    CVector collisionDist;
                    CColModel* victimPedCol = &gpTempColModels->ms_colModelPed1;
                    bool useLocalPos = false;
                    if (victimPedState == PED_FALL || (victimPedState == PED_DIE && (!victimPed || victimPed->bIsPedDieAnimPlaying)) ||
                        (victimPed && (victimPed->m_nWaitState == WAITSTATE_SIT_IDLE || victimPed->m_nWaitState == WAITSTATE_SUN_BATHE_IDLE)))
                    {
                        useLocalPos = true;
                        CPedModelInfo* pmi = (CPedModelInfo*)CModelInfo::GetModelInfo(victimPed->GetModelIndex());
                        victimPedCol = pmi->AnimatePedColModelSkinnedWorld(victimPed->GetClump());
                    }
                    else if (victimPed->DyingOrDead())
                    {
                        victimPedCol = &CTempColModels::ms_colModelPedGroundHit;
                    }

                    int32 s = 0;
                    while (s < victimPedCol->numSpheres)
                    {
                        CColSphere* sphere = &victimPedCol->spheres[s];

                        if (useLocalPos)
                            collisionDist = sphere->center - fireSource;
                        else
                            collisionDist = victimPedPos + sphere->center - fireSource;

                        if (SQR(sphere->radius + info->m_fRadius) > collisionDist.MagnitudeSqr())
                        {
                            collided = true;
                            break;
                        }
                        s++;
                    }

                    if (!((victimPed && victimPed->IsPlayer()
#ifdef GTA_NETWORK
                        || mgPed && mgPed->GetID() <= eElementID::MG_ELEMENT_PLAYER_PED_ID
#endif
                        ) && victimPedState == PED_GETUP))
                    {
                        if (collided)
                        {
                            float victimPedHealth = victimPed ? victimPed->m_fHealth : 0.0f;

                            CVector bloodPos = fireSource + (collisionDist * 0.7f);

                            CVector2D posOffset(shooterPed->GetPosition().x - victimPedPos.x, shooterPed->GetPosition().y - victimPedPos.y);

                            int32 localDir = 0;
                            if (victimPed)
                                localDir = victimPed->GetLocalDirection(posOffset);
#ifdef GTA_NETWORK
                            else
                                localDir = CPed::GetLocalDirection(posOffset, mgPed->GetSync().ped->m_fRotationCur);
#endif

                            bool isHeavy = m_eWeaponType == WEAPONTYPE_BASEBALLBAT
                                || m_eWeaponType == WEAPONTYPE_NIGHTSTICK
                                || m_eWeaponType == WEAPONTYPE_GOLFCLUB
                                || m_eWeaponType == WEAPONTYPE_KATANA
                                || m_eWeaponType == WEAPONTYPE_KNIFE
                                || m_eWeaponType == WEAPONTYPE_CLEAVER
                                || m_eWeaponType == WEAPONTYPE_MACHETE;

                            if (shooterPed->m_fDamageImpulse == 0.0f)
                                shooterPed->m_pDamageEntity = victimPed;

                            damageEntityRegistered = 3;

                            if (victimPed)
                            {
                                if (victimPed->InVehicle())
                                {
                                    CVehicle* victimVeh = victimPed->m_pMyVehicle;
                                    if (victimVeh)
                                    {
                                        if (victimVeh->IsBike() || victimVeh->IsBmx())
                                        {
                                            CBike* victimBike = (CBike*)victimVeh;
                                            victimBike->KnockOffRider(m_eWeaponType, localDir, victimPed, false);
                                            if (victimBike->pDriver)
                                                victimBike->pDriver->ReactToAttack(shooterPed);
                                            else
                                            {
                                                if (victimVeh->GetPassenger(0))
                                                    victimVeh->GetPassenger(0)->ReactToAttack(shooterPed);
                                            }
                                            continue;
                                        }
                                    }
                                }

                                if (!victimPed->DyingOrDead())
                                    victimPed->ReactToAttack(shooterPed);

#ifdef TMP_OLD_COMBAT
                                uint8 hitLevel = HITLEVEL_HIGH;
                                if (isHeavy && (victimPed->OnGround() || victimPed->m_nWaitState == WAITSTATE_SUN_BATHE_IDLE))
                                    hitLevel = HITLEVEL_GROUND;

                                victimPed->StartFightDefend(localDir, hitLevel, 10);
#endif
                            }

                            damage = 0.0f;
                            if (victimPedState != PED_DIE && victimPedState != PED_DEAD)
                            {
                                float baseDamage = bQuadDamage ? Min(4.0f * info->m_nDamage, 255.0f) : (float)info->m_nDamage;

                                if (shooterPed->IsPlayer() && isHeavy && anim2Playing)
                                    damage = 100.0f;
                                else if (shooterPed->IsPlayer() && ((CPlayerPed*)shooterPed)->bAdrenalineActive)
                                    damage = baseDamage * 3.5f;
#ifdef GTA_NETWORK
                                else if ((victimPed && victimPed->IsPlayer() || mgPed && mgPed->GetID() <= eElementID::MG_ELEMENT_PLAYER_PED_ID) && isHeavy)
                                    damage = baseDamage * 2.0f;
#else
                                else if (victimPed && victimPed->IsPlayer() && isHeavy)
                                    damage = baseDamage * 2.0f;
#endif
                                else if (shooterPed->IsPlayer() && m_eWeaponType == WEAPONTYPE_KATANA)
                                    damage = 100.0f;
                                else
                                    damage = baseDamage;

                                if (victimPed)
                                    victimPed->InflictDamage(shooterPed, m_eWeaponType, (int32)damage, PEDPIECE_TORSO, localDir);
                            }

                            if (CGame::nastyGame && victimEnt->GetIsOnScreen())
                            {
                                CVector dir = collisionDist * RecipSqrt(1.0f, collisionDist.MagnitudeSqr());

                                CParticle::AddParticle(PARTICLE_BLOOD, bloodPos, dir);
                                CParticle::AddParticle(PARTICLE_BLOOD, bloodPos, dir);
                                CParticle::AddParticle(PARTICLE_BLOOD, bloodPos, dir);

                                if (isHeavy)
                                {
                                    dir.x += CGeneral::GetRandomNumberInRange(-0.05f, 0.05f);
                                    dir.y += CGeneral::GetRandomNumberInRange(-0.05f, 0.05f);
                                    CParticle::AddParticle(PARTICLE_BLOOD, bloodPos, dir);

                                    dir.x += CGeneral::GetRandomNumberInRange(-0.05f, 0.05f);
                                    dir.y += CGeneral::GetRandomNumberInRange(-0.05f, 0.05f);
                                    CParticle::AddParticle(PARTICLE_BLOOD, bloodPos, dir);
                                }

                                if (m_eWeaponType == WEAPONTYPE_CHAINSAW)
                                {
                                    if (victimPedState != PED_DEAD && !((CTimer::GetFrameCounter() + 17) & 1) || victimPedState == PED_DEAD && !((CTimer::GetFrameCounter() + 17) & 3))
                                    {
                                        CParticle::AddParticle(PARTICLE_TEST, bloodPos, CVector(0.0f, 0.0f, 0.0f), nil, 0.2f);
                                    }
                                    CVector newDir(dir);
                                    newDir.z += 0.2f;
                                    CParticle::AddParticle(PARTICLE_BLOOD_SMALL, bloodPos, newDir);
                                    CParticle::AddParticle(PARTICLE_BLOOD, bloodPos, newDir);
                                    newDir.z = dir.z + 0.1f;
                                    CParticle::AddParticle(PARTICLE_BLOOD, bloodPos, newDir);
                                    newDir.x = 0.0f;
                                    newDir.y = 0.0f;
                                    newDir.z = 0.01f;
                                    CParticle::AddParticle(PARTICLE_DEBRIS2, bloodPos, newDir);

                                    if (shooterPed->IsPed() && field_0 < 0)
                                    {
                                        DMAudio.PlayOneShot(shooterPed->m_audioEntityId, SOUND_205, 1.0f);
                                        field_0 = CGeneral::GetRandomNumberInRange(0, 3);
                                    }
                                    else
                                    {
                                        field_0--;
                                    }

                                    /*CVector dropDir(CGeneral::GetRandomNumberInRange(-0.15f, 0.15f), CGeneral::GetRandomNumberInRange(0.1f, 0.35f), 0.f);
                                    CVector dropPos(CGeneral::GetRandomNumberInRange(SCREEN_STRETCH_X(50.0f), SCREEN_STRETCH_FROM_RIGHT(50.0f)),
                                        CGeneral::GetRandomNumberInRange(SCREEN_STRETCH_Y(50.0f), SCREEN_STRETCH_FROM_BOTTOM(50.0f)), 1.f);
                                    CParticle::AddParticle(PARTICLE_BLOODDROP, dropPos, dropDir, nil, CGeneral::GetRandomNumberInRange(0.1f, 0.15f),
                                        CRGBA(0, 0, 0, 0), 0, 0, CGeneral::GetRandomNumber() & 1, 0);
                                    */
                                }
                                if (info->m_AnimToPlay == ASSOCGRP_KNIFE)
                                {
                                    dir += 0.1f * shooterPed->GetUp() + 0.05f * shooterPed->GetRight();
                                    CParticle::AddParticle(PARTICLE_BLOOD_SPURT, bloodPos, dir);
                                    CParticle::AddParticle(PARTICLE_BLOOD_SPURT, bloodPos, dir);
                                    CParticle::AddParticle(PARTICLE_BLOOD_SPURT, bloodPos, dir);
                                }
                            }

                            if (victimPed)
                            {
                                if (victimPedState != PED_FALL && victimPedState != PED_DIE && victimPedState != PED_DEAD)
                                {
                                    if (victimPed->m_fHealth > 0.0f && (victimPed->m_fHealth < 30.0f && victimPedHealth > 30.0f ||
                                        !victimPed->IsPlayer() && (isHeavy || m_eWeaponType == WEAPONTYPE_BRASSKNUCKLE)))
                                    {
                                        posOffset.Normalise();
                                        victimPed->bIsStanding = false;
                                        if (m_eWeaponType == WEAPONTYPE_CHAINSAW)
                                            victimPed->ApplyMoveForce(posOffset.x * -2.0f, posOffset.y * -2.0f, 2.0f);
                                        else
                                            victimPed->ApplyMoveForce(posOffset.x * -5.0f, posOffset.y * -5.0f, 3.0f);

                                        if (isHeavy && !victimPed->IsPlayer())
                                            victimPed->SetFall(3000, AnimationId(ANIM_STD_HIGHIMPACT_FRONT + localDir), false);
                                        else
                                            victimPed->SetFall(1500, AnimationId(ANIM_STD_HIGHIMPACT_FRONT + localDir), false);

                                        shooterPed->SetSeekTarget(victimPed);
                                    }
                                }
                                else if (victimPed->m_nPedState == PED_DIE && !anim2Playing)
                                {
                                    posOffset.Normalise();
                                    victimPed->bIsStanding = false;
                                    if (m_eWeaponType == WEAPONTYPE_CHAINSAW)
                                        victimPed->ApplyMoveForce(-posOffset.x, -posOffset.y, 1.0f);
                                    else
                                        victimPed->ApplyMoveForce(posOffset.x * -5.0f, posOffset.y * -5.0f, 3.0f);
                                }
                            }

                            m_eWeaponState = WEAPONSTATE_MELEE_MADECONTACT;

                            if (victimPed)
                            {
                                if (m_eWeaponType != WEAPONTYPE_KNIFE &&
                                    m_eWeaponType != WEAPONTYPE_MACHETE &&
                                    m_eWeaponType != WEAPONTYPE_KATANA &&
                                    m_eWeaponType != WEAPONTYPE_CHAINSAW)
                                {
                                    if (victimPed->m_nPedType == PEDTYPE_COP)
                                        CEventList::RegisterEvent(EVENT_ASSAULT_POLICE, EVENT_ENTITY_PED, victimPed, shooterPed, 2000);
                                    else
                                        CEventList::RegisterEvent(EVENT_ASSAULT, EVENT_ENTITY_PED, victimPed, shooterPed, 2000);
                                }
                                else
                                {
                                    if (victimPed->m_nPedType == PEDTYPE_COP)
                                        CEventList::RegisterEvent(EVENT_ASSAULT_NASTYWEAPON_POLICE, EVENT_ENTITY_PED, victimPed, shooterPed, 2000);
                                    else
                                        CEventList::RegisterEvent(EVENT_ASSAULT_NASTYWEAPON, EVENT_ENTITY_PED, victimPed, shooterPed, 2000);
                                }
                            }
#ifdef GTA_NETWORK
                            else if (mgPed)
                            {
                                cMultiGame& Game = cMultiGame::Instance();
                                net::pckt_melee packet{};
                                packet.pckt_size = sizeof(net::pckt_melee);
                                packet.pckt_id = gtMP_PacketIDs.melee.pckt_id;
                                packet.blood_pos = bloodPos;
                                packet.collision_dist = collisionDist;
                                packet.victim_id = mgPed->GetID();
                                packet.shooter_id = Game.GetElementFromEntity(shooterPed)->GetID();
                                packet.localDir = localDir;
                                packet.weapon = m_eWeaponType;
                                packet.damage = (uint8)damage;
                                packet.bIsHeavy = isHeavy;
                                packet.bAnim2Playing = anim2Playing;
                                // no pieceB?
                                Game.SendMessagePriority(packet, mgPed->GetOwner());
                            }
#endif
                        }
                    }
                }
            }
        }
    }

#ifdef GTA_NETWORK
    CEntity* pNearEnt = CWorld::TestSphereAgainstWorld(fireSource, info->m_fRadius, nil, false, true, false, false, false, false, true);
    if (pNearEnt && pNearEnt->IsMultiplayer())
    {
        sElement* pElem = ((cPhysicalMG*)pNearEnt)->GetElement().element;
        sVehicle* pVehicle = pElem->HasCapability(sVehicle::Capability()) ? (sVehicle*)pElem : nil;
    
        if (pVehicle)
        {
            CVector collisionDist = pNearEnt->GetPosition() - fireSource;
            collisionDist.Normalise();

            cMultiGame& Game = cMultiGame::Instance();
            net::pckt_melee packet{};
            packet.pckt_size = sizeof(net::pckt_melee);
            packet.pckt_id = gtMP_PacketIDs.melee.pckt_id;
            packet.blood_pos = fireSource;
            packet.collision_dist = collisionDist;
            packet.victim_id = pVehicle->GetID();
            packet.shooter_id = Game.GetElementFromEntity(FindPlayerPed())->GetID(); // not shooterPed?
            packet.localDir = 0;
            packet.weapon = m_eWeaponType;
            int32 damage = bQuadDamage ? Min(4 * info->m_nDamage, 255) : info->m_nDamage;
            packet.damage = (uint8)damage;
            packet.bIsHeavy = true;
            packet.bAnim2Playing = anim2Playing;
            packet.pieceB = gaTempSphereColPoints[0].pieceB;
            Game.SendMessagePriority(packet, pVehicle->GetOwner());
        }
    }
#endif

    CVehicle* nearVeh = (CVehicle*)CWorld::TestSphereAgainstWorld(fireSource, info->m_fRadius, nil, false, true, false, false, false, false, false);
    if (nearVeh && nearVeh->IsCar())
    {
        CAutomobile* nearCar = (CAutomobile*)nearVeh;
        m_eWeaponState = WEAPONSTATE_MELEE_MADECONTACT;
        if (shooterPed == FindPlayerPed())
        {
            if (nearCar->IsLawEnforcementVehicle())
            {
                if (CWanted::WorkOutPolicePresence(shooterPed->GetPosition(), 40.0f) > 0)
                    FindPlayerPed()->SetWantedLevelNoDrop(1);
            }
        }
        float oldHealth = nearCar->m_fHealth;
        if (m_eWeaponType == WEAPONTYPE_CHAINSAW)
        {
            for (int32 i = 0; i < 4; i++)
            {
                CParticle::AddParticle(PARTICLE_SPARK_SMALL, gaTempSphereColPoints[0].point, CVector(0.0f, 0.0f, 0.3f));
                CParticle::AddParticle(PARTICLE_SPARK, gaTempSphereColPoints[0].point, gaTempSphereColPoints[0].normal * 0.1f);
            }
        }
        int32 vehDmg = bQuadDamage ? Min(4 * info->m_nDamage, 255) : info->m_nDamage;
        if (m_eWeaponType == WEAPONTYPE_CHAINSAW)
        {
            nearCar->VehicleDamage(vehDmg * (0.00075f * nearCar->m_pHandling->fMass), gaTempSphereColPoints[0].pieceB, nil, nil, nil, WEAPONTYPE_RAMMEDBYCAR);

            // CParticle::AddParticle(PARTICLE_HEATHAZE, gaTempSphereColPoints[0].point, CVector(0.0f, 0.0f, 0.0f), 0, 0.0f, 0, 0, 0, 0);
        }
        else
        {
            nearCar->VehicleDamage(vehDmg * (0.01f * nearCar->m_pHandling->fMass), gaTempSphereColPoints[0].pieceB, nil, nil, nil, WEAPONTYPE_RAMMEDBYCAR);
        }
        if (nearCar->m_fHealth < oldHealth)
        {
            nearCar->m_nLastWeaponToDamage = m_eWeaponType;
            nearCar->m_pLastDamageEntity = shooterPed;
        }
        if (shooterPed->m_fDamageImpulse == 0.0f)
        {
            shooterPed->m_pDamageEntity = nearCar;
            nearCar->RegisterReference(&shooterPed->m_pDamageEntity);
        }
        damageEntityRegistered = 2;
        if (FindPlayerPed()->GetWeapon() == this && nearCar->VehicleCreatedBy != MISSION_VEHICLE)
        {
            if (nearCar->AutoPilot.m_nDrivingStyle != DRIVINGSTYLE_PLOUGH_THROUGH && (CGeneral::GetRandomTrueFalse() || nearCar->AutoPilot.m_nCarMission != MISSION_CRUISE))
            {
                int leaveCarDelay = 200;
                CPed* driver = nearCar->pDriver;
                if (driver && driver->CharCreatedBy != MISSION_CHAR)
                {
                    if (driver->m_pedStats->m_temper <= driver->m_pedStats->m_fear)
                    {
                        driver->SetObjective(OBJECTIVE_FLEE_ON_FOOT_TILL_SAFE);
                    }
                    else
                    {
                        driver->SetObjective(OBJECTIVE_KILL_CHAR_ON_FOOT, FindPlayerPed());
                        driver->m_objectiveTimer = CTimer::GetTimeInMilliseconds() + 10000;
                        driver->m_prevObjective = OBJECTIVE_KILL_CHAR_ON_FOOT;
                    }
                    driver->m_leaveCarTimer = CTimer::GetTimeInMilliseconds() + 200;
                    leaveCarDelay = 400;
                }
                for (int32 j = 0; j < nearCar->GetNumPassengers(); ++j)
                {
                    CPed* passenger = nearCar->pPassengers[j];
                    if (passenger && passenger->CharCreatedBy != MISSION_CHAR)
                    {
                        nearCar->pPassengers[j]->SetObjective(OBJECTIVE_FLEE_ON_FOOT_TILL_SAFE);
                        passenger->m_leaveCarTimer = CTimer::GetTimeInMilliseconds() + leaveCarDelay;
                        leaveCarDelay += 200;
                    }
                }
            }
            else
            {
                CPed* driver = nearCar->pDriver;
                if (driver)
                {
                    if (driver->m_objective != OBJECTIVE_LEAVE_CAR && driver->m_objective != OBJECTIVE_KILL_CHAR_ON_FOOT &&
                        driver->m_objective != OBJECTIVE_FLEE_ON_FOOT_TILL_SAFE)
                    {
                        if (nearCar->AutoPilot.m_nDrivingStyle != DRIVINGSTYLE_PLOUGH_THROUGH)
                            nearCar->AutoPilot.m_nCruiseSpeed = nearCar->AutoPilot.m_nCruiseSpeed * 1.5f;

                        nearCar->AutoPilot.m_nDrivingStyle = DRIVINGSTYLE_PLOUGH_THROUGH;
                    }
                }
            }
        }
    }

    if (m_eWeaponType == WEAPONTYPE_CHAINSAW)
    {
        CEntity* nearStatic = (CObject*)CWorld::TestSphereAgainstWorld(fireSource, info->m_fRadius, nil, true, false, false, true, false, false, false);
        if (nearStatic)
        {
            for (int32 i = 0; i < 4; i++)
            {
                CParticle::AddParticle(PARTICLE_SPARK_SMALL, gaTempSphereColPoints[0].point, CVector(0.0f, 0.0f, 0.3f), 0, 0.0f, 0, 0, 0, 0);
                CParticle::AddParticle(PARTICLE_SPARK, gaTempSphereColPoints[0].point, 0.1f * gaTempSphereColPoints[0].normal, 0, 0.0f, 0, 0, 0, 0);
            }

            // CParticle::AddParticle(PARTICLE_HEATHAZE, gaTempSphereColPoints[0].point, CVector(0.0f, 0.0f, 0.0f), 0, 0.0f, 0, 0, 0, 0);

            if (!damageEntityRegistered)
            {
                m_eWeaponState = WEAPONSTATE_MELEE_MADECONTACT;
                if (shooterPed->m_fDamageImpulse == 0.0f)
                {
                    shooterPed->m_pDamageEntity = nearStatic;
                    nearStatic->RegisterReference(&shooterPed->m_pDamageEntity);
                }
            }
            if (nearStatic->IsObject() &&
                (((CObject*)nearStatic)->m_nCollisionDamageEffect >= DAMAGE_EFFECT_SMASH_AND_DAMAGE_TRAFFICLIGHTS || ((CObject*)nearStatic)->m_nHealth > 0))
                ((CObject*)nearStatic)->ObjectDamage(200.0f);
        }
    }

    return true;
}

bool CWeapon::FireInstantHit(CEntity* shooter, CVector* fireSource, CEntity* targetEntity, CVector* targetPos)
{
    ASSERT(shooter != nil);
    ASSERT(fireSource != nil);

    CWeaponInfo* info = GetInfo();

    CVector source, target;
    CColPoint point;
    CEntity* victim = nil;
    bool bHitWater = false;

    if (targetPos)
    {
        target = *targetPos;
        source = *fireSource;
    }

    CVector* fireSourceOld = fireSource;
    source = *fireSource;

    float heading = RADTODEG(shooter->GetForward().Heading());
    float angle = DEGTORAD(heading);

    bool changed_heading = false;

    CVector2D ahead(-Sin(angle), Cos(angle));
    ahead.Normalise();

    CVector vel = ((CPed*)shooter)->m_vecMoveSpeed;
    int32 shooterMoving = false;

    if (Abs(vel.x) > 0.0f && Abs(vel.y) > 0.0f)
        shooterMoving = true;

    if (shooter == FindPlayerPed())
    {
        static float prev_heading = 0.0f;
        float heading_diff = fabs(((CPed*)shooter)->m_fRotationCur - prev_heading);
        prev_heading = ((CPed*)shooter)->m_fRotationCur;
        if (heading_diff > 0.0f)
            changed_heading = true;
    }

    bool bQuadDamage = false;
    if (shooter == FindPlayerPed() && FindPlayerPed()->HasQuadDamage())
        bQuadDamage = true;

#ifdef EX_CODE
    if (gb_feature_CarGunLol && shooter == FindPlayerPed())
    {
        //int32 modelId = MI_INFERNUS;
        //if (!CStreaming::HasModelLoaded(modelId))
        //{
        //    CStreaming::RequestModel(modelId, STREAMFLAGS_DONT_REMOVE);
        //    CStreaming::LoadAllRequestedModels(false);
        //}

        //if (CStreaming::HasModelLoaded(modelId))
        //{
        //    CVehicle* pVehicle = new CAutomobile(modelId, RANDOM_VEHICLE);
        //    if (pVehicle)
        //    {
        //        CVector dir = target - *fireSource;
        //        dir.Normalise();

        //        CVector spawnPos = *fireSource + dir * 4.5f;
        //        pVehicle->SetPosition(spawnPos);

        //        float fireHeading = CGeneral::GetATanOfXY(dir.x, dir.y) - HALFPI;
        //        pVehicle->SetHeading(fireHeading);
        //        pVehicle->GetMatrix().UpdateRW();
        //        pVehicle->UpdateRwFrame();

        //        pVehicle->SetStatus(STATUS_PHYSICS);
        //        pVehicle->bEngineOn = true;

        //        //pVehicle->SetMoveSpeed(dir * 1.8f);
        //        //pVehicle->SetTurnSpeed(dir * 0.15f);

        //        CWorld::Add(pVehicle);
        //        //CStreaming::SetModelIsDeletable(modelId);
        //    }
        //}
    }
#endif

    if (targetEntity)
    {
        CVehicle* targetVeh = (CVehicle*)targetEntity;
        if (targetVeh->pDriver && targetVeh->pDriver->bIsOccupant)
            targetVeh->pDriver->bUsesCollision = true;

        for (int32 i = 0; i < targetVeh->m_nNumMaxPassengers; i++)
        {
            CPed* pass = targetVeh->GetPassenger(i);
            if (pass && pass->bIsOccupant)
                pass->bUsesCollision = true;
        }

        bool bHitOccupant = false;
        if (ProcessLineOfSight(source, target, point, victim, m_eWeaponType, shooter, false, false, true, false, false, true, false, true))
        {
#ifdef FIX_BUGS
            if (victim && victim->IsPed())
#else
            if (victim->IsPed())
#endif
            {
                CPed* hitPed = (CPed*)victim;
                if (hitPed->bIsOccupant && hitPed->InVehicle() && hitPed->m_pMyVehicle == targetVeh)
                    bHitOccupant = true;
            }
        }

        if (targetVeh->pDriver)
            targetVeh->pDriver->bUsesCollision = false;

        for (int32 i = 0; i < targetVeh->m_nNumMaxPassengers; i++)
        {
            if (targetVeh->GetPassenger(i))
                targetVeh->GetPassenger(i)->bUsesCollision = false;
        }

        if (!bHitOccupant)
            return false;
    }
    else if (shooter->IsPed() && ((CPed*)shooter)->m_pPointGunAt)
    {
        CPed* shooterPed = (CPed*)shooter;
        if (shooterPed->bIsDoingDriveby || shooterPed->bIsHeliFlybyActive || (shooterPed->m_pedIK.m_flags & CPedIK::GUN_POINTED_SUCCESSFULLY))
        {
            float inaccuracy = (float)(100.0f - shooterPed->m_wepAccuracy);
            CEntity* threatAttack = shooterPed->m_pPointGunAt;

            target = threatAttack->GetPosition();

#ifdef GTA_NETWORK
            if (gIsMultiplayerGame && threatAttack->IsMultiplayer() && shooter == FindPlayerPed())
            {
                CPlayerPed* playerShooter = (CPlayerPed*)shooter;
                target = playerShooter->m_vecWeaponTarget;
                inaccuracy = (playerShooter->m_fFreeAimDistanceBlendMG + playerShooter->m_fFreeAimDistanceMG) * 1.0f;
                playerShooter->bCCD_80 = true;
            }
            else
#endif
                if (threatAttack->IsPed())
                {
                    ((CPed*)threatAttack)->m_pedIK.GetComponentPosition(target, PED_MID);
                    ((CPed*)threatAttack)->ReactToPointGun(shooter);
                }
                else
                {
                    target = threatAttack->GetPosition();
                }

            target -= source;
            float distToTarget = Max(target.Magnitude(), 0.01f);
            target *= info->m_fRange / distToTarget;
            target += source;

            if (shooter == FindPlayerPed() && inaccuracy != 0.0f)
            {
                float newInaccuracy = fPlayerAimScale * FindPlayerPed()->m_fAttackButtonCounter *
                    (inaccuracy * Min(1.0f, fPlayerAimScaleDist / distToTarget));
                if (FindPlayerPed()->bIsDucking)
                    newInaccuracy *= 0.4f;

                if (!FindPlayerPed()->bFreeAimingActive)
                {
                    target.x += CGeneral::GetRandomNumberInRange(-0.15f, 0.15f) * newInaccuracy;
                    target.y += CGeneral::GetRandomNumberInRange(-0.15f, 0.15f) * newInaccuracy;
                    target.z += CGeneral::GetRandomNumberInRange(-0.2f, 0.2f) * newInaccuracy;
                }

                int32 dmg = bQuadDamage ? Min(4 * info->m_nDamage, 255) : info->m_nDamage;
                FindPlayerPed()->m_fAttackButtonCounter += dmg * 0.04f;
            }
            else if (inaccuracy > 0.0f)
            {
                if (threatAttack == FindPlayerPed())
                {
                    float speed = Min(0.33f, FindPlayerPed()->m_vecMoveSpeed.Magnitude());
                    inaccuracy *= (0.3f * speed * 100.0f / 33.0f + 0.8f);
                }
                target.x += CGeneral::GetRandomNumberInRange(-0.2f, 0.2f) * inaccuracy;
                target.y += CGeneral::GetRandomNumberInRange(-0.2f, 0.2f) * inaccuracy;
                target.z += CGeneral::GetRandomNumberInRange(-0.1f, 0.1f) * inaccuracy;
            }

            if (shooter == FindPlayerPed())
                CWorld::bIncludeDeadPeds = true;

            CWorld::bIncludeBikers = true;
            CWorld::bIncludeCarTyres = true;
            bool hasHit = ProcessLineOfSight(source, target, point, victim, m_eWeaponType, shooter, true, true, true, true, true, false, false, true);
            if (hasHit)
                CheckForShootingVehicleOccupant(&victim, &point, m_eWeaponType, source, target);

            bHitWater = CheckBulletWaterCollision(source, target, point, hasHit);
            CWorld::bIncludeCarTyres = false;
            CWorld::bIncludeDeadPeds = false;
            CWorld::bIncludeBikers = false;
        }
        else
        {
            target.x = info->m_fRange;
            target.y = 0.0f;
            target.z = 0.0f;

            shooterPed->TransformToNode(target, PED_HANDR);

            CWorld::bIncludeBikers = true;
            ProcessLineOfSight(source, target, point, victim, m_eWeaponType, shooter, true, true, true, true, true, false, false, true);
            CWorld::bIncludeBikers = false;
        }
#ifdef FIX_BUGS
        // fix muzzleflash rotation
        heading = CGeneral::GetAngleBetweenPoints(source.x, source.y, target.x, target.y);
        angle = DEGTORAD(heading);

        ahead = CVector2D(-Sin(angle), Cos(angle));
        ahead.Normalise();
#endif

#ifdef FIX_BUGS // free aim point
        if (shooter == FindPlayerPed() && FindPlayerPed()->bFreeAimingActive)
        {
            CEntity* threatAttack = ((CPed*)shooter)->m_pPointGunAt;
            CVector aimOrigin;
            TheCamera.Cams[TheCamera.ActiveCam].GetFreeAimPositionAbovePlayer(aimOrigin, FindPlayerPed());
            CVector aimDir = threatAttack->GetPosition() - aimOrigin;
            float aimDist = Max(aimDir.Magnitude(), 0.01f);
            CVector exactEnd = aimOrigin + aimDir * (info->m_fRange / aimDist);

            if (DotProduct(threatAttack->GetPosition() - *fireSource, shooterPed->GetForward()) > 0.25f)
            {
                CVector diff = (threatAttack->GetPosition() - *fireSource);
                diff.Normalise();
                target = *fireSource + diff * info->m_fRange;
            }
        }
#endif
    }
    else if (shooter == FindPlayerPed() && TheCamera.Cams[0].Using3rdPersonMouseCam())
    {
#ifdef FREE_CAM2
        if (CCamera::bFreeCam)
        {
            CPlayerPed* shooterPed = (CPlayerPed*)shooter;
            Find3rdPersonCamTargetVectorFromCachedVectors(info->m_fRange, *fireSource, source, target, shooterPed->m_cachedCamSource, shooterPed->m_cachedCamFront, shooterPed->m_cachedCamUp);

            if ((shooterPed->m_pedIK.m_flags & CPedIK::GUN_POINTED_SUCCESSFULLY) == 0)
            {
                target.x = info->m_fRange;
                target.y = 0.0f;
                target.z = 0.0f;

                shooterPed->TransformToNode(target, PED_HANDR);
            }
        }
        else
#endif
        {
            TheCamera.Find3rdPersonCamTargetVector(info->m_fRange, *fireSource, source, target);
        }

#ifdef FIX_BUGS
        // fix muzzleflash rotation
        heading = CGeneral::GetAngleBetweenPoints(source.x, source.y, target.x, target.y);
        angle = DEGTORAD(heading);

        ahead = CVector2D(-Sin(angle), Cos(angle));
        ahead.Normalise();
#endif
        CWorld::bIncludeBikers = true;
        CWorld::bIncludeDeadPeds = true;
        CWorld::bIncludeCarTyres = true;
        ProcessLineOfSight(source, target, point, victim, m_eWeaponType, shooter, true, true, true, true, true, false, false, true);
        CWorld::bIncludeBikers = false;
        CWorld::bIncludeDeadPeds = false;
        CWorld::bIncludeCarTyres = false;

        if (victim)
            CheckForShootingVehicleOccupant(&victim, &point, m_eWeaponType, source, target);

        int32 rotSpeed = 1;
        if (m_eWeaponType == WEAPONTYPE_M4)
            rotSpeed = 4;
        else if (m_eWeaponType == WEAPONTYPE_M60)
            rotSpeed = 2;

        CVector bulletPos;
        if (CHeli::TestBulletCollision(&source, &target, &bulletPos, 4))
        {
            for (int32 i = 0; i < 16; i++)
                CParticle::AddParticle(PARTICLE_SPARK, bulletPos, CVector(0.0f, 0.0f, 0.0f), nil, 0.0f, rotSpeed);
        }
    }
    else
    {
        if (shooter->GetModelIndex() == MI_HUNTER || shooter->GetModelIndex() == MI_SEASPAR ||
            shooter->GetModelIndex() == MI_AUTOGYRO /*|| shooter->GetModelIndex() == MI_SPARROW*/)
        {
            float inaccuracyMult = 0.6f;
            target = shooter->GetForward();
            if (shooter->GetStatus() == STATUS_PLAYER)
            {
                target *= info->m_fRange;
                target += source;
                CWeapon::DoDriveByAutoAiming(FindPlayerPed(), (CVehicle*)shooter, &source, &target);
                target -= source;
                target.Normalise();
                if (shooter->GetModelIndex() == MI_SEASPAR /*|| shooter->GetModelIndex() == MI_SPARROW*/)
                    inaccuracyMult = 0.1f;
                else if (shooter->GetModelIndex() == MI_AUTOGYRO)
                    inaccuracyMult = 0.075f;
                else
                    inaccuracyMult = 0.3f;
            }
            target.x += CGeneral::GetRandomNumberInRange(-0.2f, 0.2f) * inaccuracyMult;
            target.y += CGeneral::GetRandomNumberInRange(-0.2f, 0.2f) * inaccuracyMult;
            target.z += CGeneral::GetRandomNumberInRange(-0.1f, 0.1f) * inaccuracyMult;

            target.Normalise();
            target *= info->m_fRange;
            target += source;
            CWorld::pIgnoreEntity = shooter;
            ProcessLineOfSight(source, target, point, victim, m_eWeaponType, shooter, true, true, true, true, true, true, false, true);
            CWorld::pIgnoreEntity = nil;

            int32 rotSpeed = 1;
            if (m_eWeaponType == WEAPONTYPE_M4)
                rotSpeed = 4;
            else if (m_eWeaponType == WEAPONTYPE_M60)
                rotSpeed = 2;

            CVector bulletPos;
            if (CHeli::TestBulletCollision(&source, &target, &bulletPos, 4))
            {
                for (int32 i = 0; i < 16; i++)
                    CParticle::AddParticle(PARTICLE_SPARK, bulletPos, CVector(0.0f, 0.0f, 0.0f), nil, 0.0f, rotSpeed);
            }
        }
        else
        {
            float shooterHeading = RADTODEG(shooter->GetForward().Heading());
            float shooterAngle = DEGTORAD(shooterHeading);

            CVector2D rotOffset(-Sin(shooterAngle), Cos(shooterAngle));
            rotOffset.Normalise();

            target = source;
            target.x += rotOffset.x * info->m_fRange;
            target.y += rotOffset.y * info->m_fRange;

            CParticle::HandleShootableBirdsStuff(shooter, source);
            if (shooter->IsPed() && ((CPed*)shooter)->bDoomAim && (shooter != FindPlayerPed() || !info->IsFlagSet(WEAPONFLAG_CANAIM)))
            {
                CWeapon::DoDoomAiming(shooter, &source, &target);
            }

            CWorld::bIncludeBikers = true;
            ProcessLineOfSight(source, target, point, victim, m_eWeaponType, shooter, true, true, true, true, true, false, false, true);
            CWorld::bIncludeBikers = false;

            int32 rotSpeed = 1;
            if (m_eWeaponType == WEAPONTYPE_M4)
                rotSpeed = 4;

            CVector bulletPos;
            if (CHeli::TestBulletCollision(&source, &target, &bulletPos, 4))
            {
                for (int32 i = 0; i < 16; i++)
                    CParticle::AddParticle(PARTICLE_SPARK, bulletPos, CVector(0.0f, 0.0f, 0.0f), nil, 0.0f, rotSpeed);
            }
        }
    }

    if (shooter->IsPed() && victim)
    {
        if (victim == ((CPed*)shooter)->m_leader)
            return false;

        if (victim->IsPed() && ((CPed*)shooter)->IsGangMember() && !((CPed*)victim)->CanBeDamagedByThisGangMember((CPed*)shooter))
            return false;
    }

    if (shooter->IsPed())
        CEventList::RegisterEvent(EVENT_GUNSHOT, EVENT_ENTITY_PED, shooter, (CPed*)shooter, 1000);
    else if (shooter->IsVehicle() && ((CVehicle*)shooter)->pDriver)
        CEventList::RegisterEvent(EVENT_GUNSHOT, EVENT_ENTITY_VEHICLE, shooter, ((CVehicle*)shooter)->pDriver, 1000);

    if (shooter == FindPlayerPed())
    {
        if (!(CTimer::GetFrameCounter() & 3))
            MakePedsJumpAtShot((CPhysical*)shooter, &source, &target);
    }

#ifdef GTA_NETWORK
    if (gIsMultiplayerGame)
    {
        cMultiGame& Game = cMultiGame::Instance();
        net::pckt_fire_instant_hit packet{};
        packet.pckt_size = sizeof(net::pckt_fire_instant_hit);
        packet.pckt_id = gtMP_PacketIDs.fire_instant_hit.pckt_id;
        packet.weapon_type = m_eWeaponType;
        packet.firing_rate = info->m_nFiringRate;
        packet.fire_source = source;
        packet.target = target;
        packet.shooter_id = Game.GetElementFromEntity(shooter)->GetID();
        packet.changed_heading = changed_heading;
        packet.shooter_moving = shooterMoving != 0;
        packet.move_speed.x = vel.x;
        packet.move_speed.y = vel.y;
        Game.SendMessage(packet, BROADCAST_PEER_GROUPID);
    }
#endif

    if (victim && victim->IsObject())
        victim->m_nLastWeaponToDamage = m_eWeaponType;

    CVector2D vel2d = CVector2D(vel);
    FireInstantHitParticles(m_eWeaponType, &source, &target, info->m_nFiringRate, shooter, &vel2d, changed_heading, shooterMoving);

    int32 rotSpeed = 1;
    if (m_eWeaponType == WEAPONTYPE_M4)
        rotSpeed = 4;
    else if (m_eWeaponType == WEAPONTYPE_M60)
        rotSpeed = 2;

    CVector bulletPos;
    if (CHeli::TestBulletCollision(&source, &target, &bulletPos, 4))
    {
        for (int32 i = 0; i < 16; i++)
            CParticle::AddParticle(PARTICLE_SPARK, bulletPos, CVector(0.0f, 0.0f, 0.0f), nil, 0.0f, rotSpeed);
    }

    DoBulletImpact(shooter, victim, &source, &target, &point, ahead);

    if (victim && victim->IsVehicle() && !targetEntity)
    {
        CVehicle* veh = (CVehicle*)victim;
        bool hasOccupant = false;

        if (veh->pDriver && veh->pDriver->bIsOccupant)
            hasOccupant = true;
        else
        {
            for (int32 i = 0; i < veh->m_nNumMaxPassengers; i++)
            {
                if (veh->GetPassenger(i) && veh->GetPassenger(i)->bIsOccupant)
                {
                    hasOccupant = true;
                    break;
                }
            }
        }

        if (hasOccupant)
            FireInstantHit(shooter, fireSourceOld, veh, &target);
    }

    return true;
}

// VCS: done
void CWeapon::AddGunFlashBigGuns(CVector start, CVector dir)
{
#if 0 // empty in vcs, moved for mp into FireInstantHitParticles
    CPointLights::AddLight(CPointLights::LIGHT_POINT,
        start, CVector(0.0f, 0.0f, 0.0f), 5.0f,
        1.0f, 0.8f, 0.0f, CPointLights::FOG_NONE, false);
    CVector gunflashPos = start;

    // Wtf did you do there R*?
    dir.Normalise();
    CVector2D ahead = dir;
    ahead.Normalise();

    CParticle::AddParticle(PARTICLE_GUNFLASH_NOANIM, gunflashPos, CVector(0.0f, 0.0f, 0.0f), nil, 0.08f);
    gunflashPos += CVector(0.06f * ahead.x, 0.06f * ahead.y, 0.0f);
    CParticle::AddParticle(PARTICLE_GUNFLASH_NOANIM, gunflashPos, CVector(0.0f, 0.0f, 0.0f), nil, 0.06f);
    gunflashPos += CVector(0.06f * ahead.x, 0.06f * ahead.y, 0.0f);
    CParticle::AddParticle(PARTICLE_GUNFLASH_NOANIM, gunflashPos, CVector(0.0f, 0.0f, 0.0f), nil, 0.06f);

    gunflashPos = start;
    gunflashPos += CVector(-0.1f * ahead.x, -0.1f * ahead.y, 0.0f);
    gunflashPos.z += 0.04f;
    CParticle::AddParticle(PARTICLE_GUNFLASH_NOANIM, gunflashPos, CVector(0.0f, 0.0f, 0.0f), nil, 0.04f);
    gunflashPos.z += 0.04f;
    CParticle::AddParticle(PARTICLE_GUNFLASH_NOANIM, gunflashPos, CVector(0.0f, 0.0f, 0.0f), nil, 0.02f);
    gunflashPos.z += 0.03f;
    CParticle::AddParticle(PARTICLE_GUNFLASH_NOANIM, gunflashPos, CVector(0.0f, 0.0f, 0.0f), nil, 0.02f);

    gunflashPos = start;
    gunflashPos += CVector(-0.1f * ahead.x, -0.1f * ahead.y, 0.0f);
    gunflashPos.z -= 0.04f;
    CParticle::AddParticle(PARTICLE_GUNFLASH_NOANIM, gunflashPos, CVector(0.0f, 0.0f, 0.0f), nil, 0.04f);
    gunflashPos.z -= 0.04f;
    CParticle::AddParticle(PARTICLE_GUNFLASH_NOANIM, gunflashPos, CVector(0.0f, 0.0f, 0.0f), nil, 0.02f);
    gunflashPos.z -= 0.03f;
    CParticle::AddParticle(PARTICLE_GUNFLASH_NOANIM, gunflashPos, CVector(0.0f, 0.0f, 0.0f), nil, 0.02f);

    CVector offset = CrossProduct(CVector(ahead.x, ahead.y, 0.0f), CVector(0.0f, 0.0f, 5.0f));
    offset.Normalise2D();

    gunflashPos = start;
    gunflashPos += CVector(-0.1f * ahead.x, -0.1f * ahead.y, 0.0f);
    gunflashPos += CVector(0.06f * offset.x, 0.06f * offset.y, 0.0f);
    CParticle::AddParticle(PARTICLE_GUNFLASH_NOANIM, gunflashPos, CVector(0.0f, 0.0f, 0.0f), nil, 0.04f);
    gunflashPos += CVector(0.04f * offset.x, 0.04f * offset.y, 0.0f);
    CParticle::AddParticle(PARTICLE_GUNFLASH_NOANIM, gunflashPos, CVector(0.0f, 0.0f, 0.0f), nil, 0.03f);
    gunflashPos += CVector(0.03f * offset.x, 0.03f * offset.y, 0.0f);
    CParticle::AddParticle(PARTICLE_GUNFLASH_NOANIM, gunflashPos, CVector(0.0f, 0.0f, 0.0f), nil, 0.02f);

    gunflashPos = start;
    gunflashPos += CVector(-0.1f * ahead.x, -0.1f * ahead.y, 0.0f);
    gunflashPos -= CVector(0.06f * offset.x, 0.06f * offset.y, 0.0f);
    CParticle::AddParticle(PARTICLE_GUNFLASH_NOANIM, gunflashPos, CVector(0.0f, 0.0f, 0.0f), nil, 0.04f);
    gunflashPos -= CVector(0.04f * offset.x, 0.04f * offset.y, 0.0f);
    CParticle::AddParticle(PARTICLE_GUNFLASH_NOANIM, gunflashPos, CVector(0.0f, 0.0f, 0.0f), nil, 0.03f);
    gunflashPos -= CVector(0.03f * offset.x, 0.03f * offset.y, 0.0f);
    CParticle::AddParticle(PARTICLE_GUNFLASH_NOANIM, gunflashPos, CVector(0.0f, 0.0f, 0.0f), nil, 0.02f);

    CVector gunsmokePos = start;
    float rnd = CGeneral::GetRandomNumberInRange(0.05f, 0.25f);
    CParticle::AddParticle(PARTICLE_GUNSMOKE2, gunsmokePos, CVector(ahead.x * rnd, ahead.y * rnd, 0.0f));
#endif
}

void CWeapon::AddGunshell(CEntity* shooter, CVector const& source, CVector2D const& direction, float size)
{
    if (!shooter)
        return;

    CVector dir(direction.x * -0.05f, direction.y * -0.05f, CGeneral::GetRandomNumberInRange(0.02f, 0.08f));

    int32 rot = CGeneral::GetRandomNumberInRange(0, 16);

    static CVector lastShellPos(0.0f, 0.0f, 0.0f);
    CVector entityPosition = shooter->GetPosition();

    CVector shooterPos = shooter->GetPosition();
    CVector diff = shooterPos - lastShellPos;

    if (Abs(diff.x) + Abs(diff.y) + Abs(diff.z) > 1.5f)
    {
        lastShellPos = shooterPos;
        CParticle::AddParticle(PARTICLE_GUNSHELL_FIRST, source, dir, nil, size, CRGBA(0, 0, 0, 0), rot, 0, 0, 0);
    }
    else
    {
        CParticle::AddParticle(PARTICLE_GUNSHELL, source, dir, nil, size, CRGBA(0, 0, 0, 0), rot, 0, 0, 0);
    }
}

void CWeapon::DoBulletImpact(CEntity* shooter, CEntity* victim, CVector* source, CVector* target, CColPoint* point, CVector2D ahead)
{
    ASSERT(shooter != nil);
    ASSERT(source != nil);
    ASSERT(target != nil);
    ASSERT(point != nil);

    CWeaponInfo* info = GetInfo();
#ifdef GTA_NETWORK
    sPed* pMgPed = nil;
#endif
    // todo FireInstantHitBulletImpact

    if (victim)
    {
        if (shooter && shooter->IsPed() && ((CPed*)shooter)->m_attachedTo == victim)
            return;

        bool bQuadDamage = false;
#ifdef FIX_BUGS
        if (shooter && shooter == FindPlayerPed() && FindPlayerPed()->HasQuadDamage())
#else
        if (shooter == FindPlayerPed() && FindPlayerPed()->HasQuadDamage())
#endif
            bQuadDamage = true;

        if (shooter)
        {
            if (shooter->IsPed() && !((CPed*)shooter)->IsPlayer())
            {
                CPed* shooterPed = (CPed*)shooter;
                CEntity* guyWePointGun = shooterPed->m_pPointGunAt;
                if (guyWePointGun)
                {
                    if (victim != guyWePointGun)
                    {
                        float distWithAim = (guyWePointGun->GetPosition() - shooter->GetPosition()).Magnitude();
                        float distWithBullet = (point->point - shooter->GetPosition()).Magnitude();
                        if (distWithAim > 0.1f && distWithBullet > 0.1f)
                        {
                            // Normalize
                            CVector aimDir = (guyWePointGun->GetPosition() - shooter->GetPosition()) * (1.0f / distWithAim);
                            CVector bulletDir = (point->point - shooter->GetPosition()) * (1.0f / distWithBullet);

                            float dotProd = DotProduct(aimDir, bulletDir);
                            float aimAndBulletAngle;
                            if (dotProd <= 0.35f)
                                aimAndBulletAngle = PI;
                            else
                                aimAndBulletAngle = Acos(dotProd);

                            if (aimAndBulletAngle <= DEGTORAD(45.0f) && (aimAndBulletAngle <= DEGTORAD(15.0f) || distWithBullet / distWithAim >= 0.75f) && distWithBullet / distWithAim >= 0.99f)
                            {
                                shooterPed->bObstacleShowedUpDuringKillObjective = false;
                                shooterPed->m_shotTime = 0;
                            }
                            else
                            {
                                shooterPed->bObstacleShowedUpDuringKillObjective = true;
                                shooterPed->m_shootTimer = 0;
                                shooterPed->m_shotTime = CTimer::GetTimeInMilliseconds();
                                if (distWithAim < 10.0f)
                                    shooterPed->SetAttackTimer(1500);
                                else
                                    shooterPed->SetAttackTimer(3000);
                            }
                        }
                    }
                }
            }
        }

        CGlass::WasGlassHitByBullet(victim, point->point);

        CVector traceTarget = point->point;
        CBulletTraces::AddTrace(source, &traceTarget, m_eWeaponType, shooter);

        if (victim->IsPed() && shooter->IsVehicle() && ((CVehicle*)shooter)->pDriver)
            shooter = ((CVehicle*)shooter)->pDriver;

        int32 pedType = 0;
#ifdef GTA_NETWORK
        if (victim->IsMultiplayer()) {
            sElement* pElem = ((cPhysicalMG*)victim)->GetElement().element;
            pMgPed = pElem && pElem->HasCapability(sPed::Capability()) ? (sPed*)pElem : nil;
        }
        bool isPed = victim->IsPed() || pMgPed;

        if (pMgPed) {
            pedType = pMgPed->GetSync().ped->m_nPedType;
        }
        else if (victim->IsPed())
            pedType = ((CPed*)victim)->m_nPedType;
#else
        bool isPed = victim->IsPed();
        if (victim->IsPed())
            pedType = ((CPed*)victim)->m_nPedType;
#endif

        if (isPed
            && shooter->IsPed()
            && (pedType != ((CPed*)shooter)->m_nPedType
                || pedType == PEDTYPE_PLAYER1 && pMgPed
                || !pMgPed && !((CPed*)shooter)->IsGangMember()
                && ((CPed*)shooter)->m_nPedType != PEDTYPE_COP))
        {
            CPed* victimPed = nil;
            int32 pedState = 0;

#ifdef GTA_NETWORK
            if (pMgPed)
            {
                victimPed = nil;
                pedState = pMgPed->GetSync().ped->m_nPedState;
            }
            else
#endif
            {
                victimPed = (CPed*)victim;
                pedState = victimPed->m_nPedState;
            }

            if (!victimPed->DyingOrDead() && victim != shooter)
            {
                CVector pos = victimPed->GetPosition();

                CVector2D posOffset(source->x - pos.x, source->y - pos.y);

                int32 localDir;
#ifdef GTA_NETWORK
                if (victimPed) {
                    localDir = victimPed->GetLocalDirection(posOffset);
                }
                else {
                    localDir = CPed::GetLocalDirection(posOffset, pMgPed->GetSync().ped->m_fRotationCur);
                }
#else
                localDir = victimPed->GetLocalDirection(posOffset);
#endif

                int32 damage = bQuadDamage ? Min(4 * info->m_nDamage, 255) : info->m_nDamage;

                if (victimPed)
                {
                    bool bOut = false;
                    if (shooter && victimPed->ShouldReactToAttack((CPed*)shooter, &bOut))
                        victimPed->ReactToAttack(shooter);

                    if (!victimPed->IsPedInControl() || victimPed->bIsDucking || victimPed->b1D9_8)
                    {
                        victimPed->InflictDamage(shooter, m_eWeaponType, (float)damage, (ePedPieceTypes)point->pieceB, localDir);
                    }
                    else if (victimPed->bCanBeShotInVehicle && (IsShotgun(m_eWeaponType) ||
                        (!victimPed->IsPlayer() &&
                            (m_eWeaponType == WEAPONTYPE_STUBBY_SHOTGUN ||
                                m_eWeaponType == WEAPONTYPE_SPAS12_SHOTGUN ||
                                m_eWeaponType == WEAPONTYPE_SHOTGUN ||
                                m_eWeaponType == WEAPONTYPE_HELICANNON ||
                                m_eWeaponType == WEAPONTYPE_M60 ||
                                m_eWeaponType == WEAPONTYPE_PYTHON))))
                    {
                        posOffset.Normalise();
                        victimPed->bIsStanding = false;

                        victimPed->ApplyMoveForce(posOffset.x * -5.0f, posOffset.y * -5.0f, 5.0f);
                        victimPed->SetFall(1500, AnimationId(ANIM_STD_HIGHIMPACT_FRONT + localDir), false);

                        victimPed->InflictDamage(shooter, m_eWeaponType, (float)damage, (ePedPieceTypes)point->pieceB, localDir);
                    }
                    else
                    {
                        if (victimPed->IsPlayer())
                        {
                            CPlayerPed* victimPlayer = (CPlayerPed*)victimPed;
                            if (victimPlayer->m_nHitAnimDelayTimer < CTimer::GetTimeInMilliseconds() && victimPed->m_nPedState != PED_DRIVING)
                            {
                                victimPed->ClearAttackByRemovingAnim();

                                CAnimBlendAssociation* asoc = victimPed->AddAnimation(victimPed->GetClump(), ASSOCGRP_STD, AnimationId(ANIM_STD_HITBYGUN_FRONT + localDir));
                                ASSERT(asoc != nil);

                                asoc->blendAmount = 0.0f;
                                asoc->blendDelta = 8.0f;

                                if (m_eWeaponType == WEAPONTYPE_M4)
                                    victimPlayer->m_nHitAnimDelayTimer = CTimer::GetTimeInMilliseconds() + 2500;
                                else
                                    victimPlayer->m_nHitAnimDelayTimer = CTimer::GetTimeInMilliseconds() + 1000;
                            }
                        }
                        else
                        {
                            victimPed->ClearAttackByRemovingAnim();

                            CAnimBlendAssociation* asoc = victimPed->AddAnimation(victimPed->GetClump(), ASSOCGRP_STD, AnimationId(ANIM_STD_HITBYGUN_FRONT + localDir));
                            ASSERT(asoc != nil);

                            asoc->blendAmount = 0.0f;
                            asoc->blendDelta = 8.0f;
                        }

                        victimPed->InflictDamage(shooter, m_eWeaponType, (float)damage, (ePedPieceTypes)point->pieceB, localDir);
                    }

                    if (victimPed->m_nPedType == PEDTYPE_COP)
                        CEventList::RegisterEvent(EVENT_SHOOT_COP, EVENT_ENTITY_PED, victim, (CPed*)shooter, 10000);
                    else
                        CEventList::RegisterEvent(EVENT_SHOOT_PED, EVENT_ENTITY_PED, victim, (CPed*)shooter, 10000);

                    //if (bKilledByVehicle)
                    //    nullsub_20(victimPedLocal);
                }
#ifdef GTA_NETWORK
                else
                {
                    cMultiGame& Game = cMultiGame::Instance();
                    net::pckt_shot_ped packet{};
                    packet.pckt_size = sizeof(net::pckt_shot_ped);
                    packet.pckt_id = gtMP_PacketIDs.shot_ped.pckt_id;
                    packet.victim_id = pMgPed->GetID();
                    packet.point = point->point;
                    packet.shooter_id = Game.GetElementFromEntity(shooter)->GetID();
                    packet.local_dir = localDir;
                    packet.weapon = m_eWeaponType;
                    packet.ped_piece = point->pieceB;
                    packet.damage_mult = bQuadDamage ? Min(4 * info->m_nDamage, 255) : info->m_nDamage;
                    packet.pos_offset.x = posOffset.x;
                    packet.pos_offset.y = posOffset.y;
                    Game.SendMessagePriority(packet, pMgPed->GetOwner());
                }
#endif

                if (CGame::nastyGame)
                {
                    uint8 bloodAmount = 8;
                    if (IsShotgun(m_eWeaponType) || m_eWeaponType == WEAPONTYPE_HELICANNON)
                        bloodAmount = 32;

                    CVector dir = (point->point - victim->GetPosition()) * 0.01f;
                    dir.z = 0.01f;

                    if (victimPed->GetIsOnScreen())
                    {
                        for (uint8 i = 0; i < bloodAmount; i++)
                            CParticle::AddParticle(PARTICLE_BLOOD_SMALL, point->point, dir);
                    }

                    if (m_eWeaponType == WEAPONTYPE_MINIGUN)
                    {
                        CParticle::AddParticle(PARTICLE_TEST, point->point, CVector(0.f, 0.f, 0.f), nil, 0.f, 0, 0, 0, 0);
                        CParticle::AddParticle(PARTICLE_TEST, point->point + CVector(0.2f, -0.2f, 0.f), CVector(0.f, 0.f, 0.f), nil, 0.f, 0, 0, 0, 0);
                        CParticle::AddParticle(PARTICLE_TEST, point->point + CVector(-0.2f, 0.2f, 0.f), CVector(0.f, 0.f, 0.f), nil, 0.f, 0, 0, 0, 0);
                    }

#ifdef GTA_NETWORK
                    if (!gIsMultiplayerGame && victimPed && victimPed->m_fHealth == 0.0f && ((CPed*)shooter)->m_pedInObjective && victim == ((CPed*)shooter)->m_pedInObjective)
#else
                    if (victimPed && victimPed->m_fHealth == 0.0f && ((CPed*)shooter)->m_pedInObjective && victim == ((CPed*)shooter)->m_pedInObjective)
#endif
                    {
                        ((CPed*)shooter)->m_shootTimer = 0;
                        ((CPed*)shooter)->m_attackTimer = 0;
                        ((CPed*)shooter)->SetAttackTimer(0);
                    }
                }
            }
            else
            {
                if (CGame::nastyGame)
                {
                    CVector dir = (point->point - victim->GetPosition()) * 0.01f;
                    dir.z = 0.01f;

                    if (victim->GetIsOnScreen())
                    {
                        for (int32 i = 0; i < 8; i++)
                            CParticle::AddParticle(PARTICLE_BLOOD_SMALL, point->point + CVector(0.0f, 0.0f, 0.15f), dir);
                    }

                    if (victimPed->Dead())
                    {
                        CAnimBlendAssociation* asoc;
                        if (RpAnimBlendClumpGetFirstAssociation(victimPed->GetClump(), ASSOC_FRONTAL))
                            asoc = victimPed->BlendAnimation(victimPed->GetClump(), ASSOCGRP_STD, ANIM_STD_HIT_FLOOR_FRONT, 8.0f);
                        else
                            asoc = victimPed->BlendAnimation(victimPed->GetClump(), ASSOCGRP_STD, ANIM_STD_HIT_FLOOR, 8.0f);

                        if (asoc)
                        {
                            asoc->SetCurrentTime(0.0f);
                            asoc->flags |= ASSOC_RUNNING;
                            asoc->flags &= ~ASSOC_FADEOUTWHENDONE;
                        }
                    }
                }
            }
        }
        else
        {
            switch (victim->GetType())
            {
                case ENTITY_TYPE_BUILDING:
                case ENTITY_TYPE_EMPIRE:
                {
                    for (int32 i = 0; i < 16; i++)
                        CParticle::AddParticle(PARTICLE_SPARK, point->point, point->normal * 0.05f);

#ifndef FIX_BUGS
                    CVector dist = point->point - (*source);
                    float distMagnitude = dist.Magnitude();
                    CVector smokePos = point->point - Max(distMagnitude / 10.0f, 0.2f) * dist / distMagnitude;
#else
                    CVector smokePos = point->point;
#endif // !FIX_BUGS

                    smokePos.x += CGeneral::GetRandomNumberInRange(-0.2f, 0.2f);
                    smokePos.y += CGeneral::GetRandomNumberInRange(-0.2f, 0.2f);
                    smokePos.z += CGeneral::GetRandomNumberInRange(-0.2f, 0.2f);

                    CParticle::AddParticle(PARTICLE_BULLETHIT_SMOKE, smokePos, CVector(0.0f, 0.0f, 0.0f));

                    break;
                }
                case ENTITY_TYPE_VEHICLE:
                {
                    if (point->pieceB >= CAR_PIECE_WHEEL_LF && point->pieceB <= CAR_PIECE_WHEEL_RR)
                    {
                        ((CVehicle*)victim)->BurstTyre(point->pieceB, true);

                        for (int32 i = 0; i < 4; i++)
                            CParticle::AddParticle(PARTICLE_BULLETHIT_SMOKE, point->point, point->normal * 0.05f);
                    }
                    else
                    {
                        ((CVehicle*)victim)->InflictDamage(shooter, m_eWeaponType, info->m_nDamage);

                        for (int32 i = 0; i < 16; i++)
                            CParticle::AddParticle(PARTICLE_SPARK, point->point, point->normal * 0.05f);

#ifndef FIX_BUGS
                        CVector dist = point->point - (*source);
                        CVector offset = dist - Max(0.2f * dist.Magnitude(), 0.5f) * CVector(ahead.x, ahead.y, 0.0f);
                        CVector smokePos = *source + offset;
#else
                        CVector smokePos = point->point;
#endif

                        CParticle::AddParticle(PARTICLE_BULLETHIT_SMOKE, smokePos, CVector(0.0f, 0.0f, 0.0f));
                    }


                    if (shooter->IsPed())
                    {
                        CPed* shooterPed = (CPed*)shooter;

                        if (shooterPed->bNotAllowedToDuck)
                        {
                            if (shooterPed->bKindaStayInSamePlace && victim != shooterPed->m_pPointGunAt)
                            {
                                shooterPed->bKindaStayInSamePlace = false;
                                shooterPed->m_duckAndCoverTimer = CTimer::GetTimeInMilliseconds() + 15000;
                            }
                        }
                    }

                    break;
                }
                case ENTITY_TYPE_OBJECT:
                {
                    // todo FireInstantHitBulletImpact
                    for (int32 i = 0; i < 8; i++)
                        CParticle::AddParticle(PARTICLE_SPARK, point->point, point->normal * 0.05f);

                    CObject* victimObject = (CObject*)victim;

                    if (!victimObject->bInfiniteMass && victimObject->m_fCollisionDamageMultiplier < 99.9f)
                    {
                        if (victimObject->GetIsStatic() && victimObject->m_fUprootLimit <= 0.0f)
                        {
                            victimObject->SetIsStatic(false);
                            victimObject->AddToMovingList();
                        }

                        if (!victimObject->GetIsStatic())
                        {
                            CVector moveForce = point->normal * -4.0f;
                            victimObject->ApplyMoveForce(moveForce.x, moveForce.y, moveForce.z);
                        }
                    }
                    else if ((victimObject->m_nCollisionDamageEffect >= DAMAGE_EFFECT_SMASH_AND_DAMAGE_TRAFFICLIGHTS || victimObject->m_nHealth > 0) && !victimObject->bBulletProof)
                    {
                        victimObject->ObjectDamage(50.0f);
                        victimObject->m_nLastWeaponToDamage = m_eWeaponType;
                    }

                    break;
                }
#ifdef GTA_NETWORK
                case ENTITY_TYPE_MULTIPLAYER:
                {
                    sElement* pElem = ((cPhysicalMG*)victim)->GetElement().element;
                    sVehicle* pVeh = (pElem && pElem->HasCapability(sVehicle::Capability())) ? (sVehicle*)pElem : nil;
                    if (pVeh)
                    {
                        cMultiGame& Game = cMultiGame::Instance();
                        net::pckt_shot_vehicle packet{};
                        packet.pckt_size = sizeof(net::pckt_shot_vehicle);
                        packet.pckt_id = gtMP_PacketIDs.shot_vehicle.pckt_id;
                        packet.shooter_id = Game.GetElementFromEntity(FindPlayerPed())->GetID(); // not shooter?
                        packet.vehicle_id = pVeh->GetID();
                        if (bQuadDamage)
                            packet.damage = Min(4 * info->m_nDamage, 255);
                        else
                            packet.damage = info->m_nDamage;
                        packet.type = m_eWeaponType;
                        Game.SendMessagePriority(packet, pVeh->GetOwner());
                    }
                    break;
                }
#endif
                default:
                    break;
            }
        }

        switch (victim->GetType())
        {
            case ENTITY_TYPE_BUILDING:
            case ENTITY_TYPE_EMPIRE:
            {
                PlayOneShotScriptObject(SCRIPT_SOUND_BULLET_HIT_GROUND_1, point->point);
                break;
            }
            case ENTITY_TYPE_VEHICLE:
            {
                CStats::BulletsThatHit++;
                DMAudio.PlayOneShot(((CPhysical*)victim)->m_audioEntityId, SOUND_WEAPON_HIT_VEHICLE, 1.0f);
                break;
            }
            case ENTITY_TYPE_PED:
            {
                CStats::BulletsThatHit++;
                DMAudio.PlayOneShot(((CPhysical*)victim)->m_audioEntityId, SOUND_WEAPON_HIT_PED, 1.0f);
                ((CPed*)victim)->Say(SOUND_PED_BULLET_HIT);
                break;
            }
            case ENTITY_TYPE_OBJECT:
            {
                CStats::BulletsThatHit++;
                PlayOneShotScriptObject(SCRIPT_SOUND_BULLET_HIT_GROUND_2, point->point);
                break;
            }
            case ENTITY_TYPE_DUMMY:
            {
                PlayOneShotScriptObject(SCRIPT_SOUND_BULLET_HIT_GROUND_3, point->point);
                break;
            }
#ifdef GTA_NETWORK
            case ENTITY_TYPE_MULTIPLAYER:
            {
                DMAudio.PlayOneShot(((CPhysical*)victim)->m_audioEntityId, pMgPed ? SOUND_WEAPON_HIT_PED : SOUND_WEAPON_HIT_VEHICLE, 1.0f);
                break;
            }
#endif
            default:
                break;
        }
    }
    else
        CBulletTraces::AddTrace(source, target, m_eWeaponType, shooter);

    if (shooter == FindPlayerPed())
        CPad::GetPad(0)->StartShake_Distance(240, 128, FindPlayerPed()->GetPosition().x, FindPlayerPed()->GetPosition().y, FindPlayerPed()->GetPosition().z);

    BlowUpExplosiveThings(victim);
}

// VCS: done
bool CWeapon::CheckBulletWaterCollision(CVector const& source, CVector const& target, CColPoint& point, bool hasHitSomething)
{
    if (target.z <= BULLET_WATER_OFFSET && (!hasHitSomething || point.point.z <= BULLET_WATER_OFFSET) && source.z > BULLET_WATER_OFFSET)
    {
        float t = (BULLET_WATER_OFFSET - source.z) / (target.z - source.z);
        CVector testPos = source + (target - source) * t;

        float waterZ;
        if (CWaterLevel::GetWaterLevel(testPos.x, testPos.y, testPos.z, &waterZ, true))
        {
            if (!hasHitSomething || point.point.z < waterZ)
            {
                point.point.x = testPos.x;
                point.point.y = testPos.y;
                point.point.z = waterZ;
                point.surfaceA = SURFACE_DEFAULT;
                point.pieceA = 0;
                point.surfaceB = SURFACE_WATER;
                point.pieceB = 0;
                return true;
            }
        }
    }

    return false;
}

bool CWeapon::FireShotgun(CEntity* shooter, CVector* fireSource)
{
    ASSERT(shooter != nil);
    ASSERT(fireSource != nil);

    CWeaponInfo* info = GetInfo();

    float heading = RADTODEG(shooter->GetForward().Heading());
    float angle = DEGTORAD(heading);

    CVector2D rotOffset(-Sin(angle), Cos(angle));
    rotOffset.Normalise();

    CVector gunflashPos = *fireSource;
    //gunflashPos += CVector(rotOffset.x * 0.1f, rotOffset.y * 0.1f, 0.0f);
    //CParticle::AddParticle(PARTICLE_GUNFLASH, gunflashPos, CVector(0.0f, 0.0f, 0.0f), nil, 0.0f);
    //gunflashPos += CVector(rotOffset.x * 0.1f, rotOffset.y * 0.1f, 0.0f);
    //CParticle::AddParticle(PARTICLE_GUNFLASH, gunflashPos, CVector(0.0f, 0.0f, 0.0f), nil, 0.15f);
    //gunflashPos += CVector(rotOffset.x * 0.1f, rotOffset.y * 0.1f, 0.0f);
    //CParticle::AddParticle(PARTICLE_GUNFLASH, gunflashPos, CVector(0.0f, 0.0f, 0.0f), nil, 0.2f);
    //CParticle::AddParticle(PARTICLE_GUNFLASH, *fireSource, CVector(0.0f, 0.0f, 0.0f), nil, 0.0f);

    CVector2D rot = rotOffset;
    float len = rot.Magnitude();
    if (len > 0.0f) {
        rot.x /= len;
        rot.y /= len;
    }
    else {
        rot.x = 0.0f;
        rot.y = 1.0f;
    }
    CMuzzleFlashes::RegisterOne(gunflashPos, CVector(-rot.x, -rot.y, 0.0f), MUZZLE_FLASH_SHORTGUN);

    CVector gunsmokePos = *fireSource;
    CParticle::AddParticle(PARTICLE_GUNSMOKE2, gunsmokePos, CVector(rotOffset.x * 0.10f, rotOffset.y * 0.10f, 0.0f), nil, 0.1f);
    CParticle::AddParticle(PARTICLE_GUNSMOKE2, gunsmokePos, CVector(rotOffset.x * 0.15f, rotOffset.y * 0.15f, 0.0f), nil, 0.1f);
    CParticle::AddParticle(PARTICLE_GUNSMOKE2, gunsmokePos, CVector(rotOffset.x * 0.20f, rotOffset.y * 0.20f, 0.0f), nil, 0.1f);
    CParticle::AddParticle(PARTICLE_GUNSMOKE2, gunsmokePos, CVector(rotOffset.x * 0.25f, rotOffset.y * 0.25f, 0.0f), nil, 0.1f);

    CEventList::RegisterEvent(EVENT_GUNSHOT, EVENT_ENTITY_PED, shooter, (CPed*)shooter, 1000);

    CPointLights::AddLight(CPointLights::LIGHT_POINT, *fireSource, CVector(0.0, 0.0, 0.0), 5.0f,
        1.0f, 0.8f, 0.0f, CPointLights::FOG_NONE, false);

    float shooterAngle;
    bool bHasAttacker = false;
    CVector attackerPos = CVector(0.0f, 0.0f, 0.0f);

    if (shooter->IsPed() && ((CPed*)shooter)->m_pPointGunAt != nil)
    {
        CEntity* threatAttack = ((CPed*)shooter)->m_pPointGunAt;
        shooterAngle = CGeneral::GetAngleBetweenPoints(threatAttack->GetPosition().x, threatAttack->GetPosition().y,
            (*fireSource).x, (*fireSource).y);

        attackerPos = threatAttack->GetPosition();
        bHasAttacker = true;
    }
    else
        shooterAngle = RADTODEG(shooter->GetForward().Heading());


    bool bHasQuadDamage = false;
    if (shooter == FindPlayerPed() && FindPlayerPed()->HasQuadDamage()) {
        bHasQuadDamage = true;
    }

    DoShotgunFire(m_eWeaponType, shooter, fireSource, bHasQuadDamage, nil, shooterAngle);

#ifdef GTA_NETWORK
    if (gIsMultiplayerGame)
    {
        cMultiGame& Game = cMultiGame::Instance();
        net::pckt_fire_shotgun packet{};
        packet.pckt_size = sizeof(net::pckt_fire_shotgun);
        packet.pckt_id = gtMP_PacketIDs.fire_shotgun.pckt_id;
        packet.weapon_type = m_eWeaponType;
        packet.fire_source = *fireSource;
        packet.angle = shooterAngle;
        packet.shooter_id = Game.GetElementFromEntity(shooter)->GetID();
        packet.pos = attackerPos;
        packet.has_attacker = bHasAttacker;
        Game.SendMessage(packet, BROADCAST_PEER_GROUPID);
    }
#endif

    if (shooter == FindPlayerPed())
        CPad::GetPad(0)->StartShake_Distance(240, 128, FindPlayerPed()->GetPosition().x, FindPlayerPed()->GetPosition().y, FindPlayerPed()->GetPosition().z);

    return true;
}

void CWeapon::DoShotgunFire(eWeaponType type, CEntity* shooter, CVector* fireSource, bool bHasQuadDamage, CVector* pvPos, float fAngle)
{
    ASSERT(shooter != nil);
    ASSERT(fireSource != nil);

    CWeaponInfo* info = CWeaponInfo::GetWeaponInfo(type);
    ASSERT(info != nil);

    int shootsAtOnce = 0;
    int checkObstacleOnShootNo = 0;
    float angleRange = 0.0f;

    switch (type)
    {
        case WEAPONTYPE_SHOTGUN:
            angleRange = DEGTORAD(9.0f);
            checkObstacleOnShootNo = 1;
            shootsAtOnce = 3;
            break;
        case WEAPONTYPE_SPAS12_SHOTGUN:
            angleRange = DEGTORAD(6.0f);
            checkObstacleOnShootNo = 1;
            shootsAtOnce = 3;
            break;
        case WEAPONTYPE_STUBBY_SHOTGUN:
            angleRange = DEGTORAD(18.0f);
            checkObstacleOnShootNo = 2;
            shootsAtOnce = 5;
            break;
        default:
            break;
    }
    bool statUpdated = false;
    float halfAngleRange = angleRange / 2.0f;
    float angleBetweenTwoShot = angleRange / (shootsAtOnce - 1.0f);

    for (int32 i = 0; i < shootsAtOnce; i++)
    {
        float shootAngle = DEGTORAD(RADTODEG(halfAngleRange - angleBetweenTwoShot * i) + fAngle);
        CVector2D shootRot(-Sin(shootAngle), Cos(shootAngle));
        shootRot.Normalise();

        CVector source, target;
        CColPoint point;
        CEntity* victim;

        if (shooter == FindPlayerPed() && TheCamera.Cams[0].Using3rdPersonMouseCam())
        {
            CVector Left;
#ifdef FREE_CAM2
            if (CCamera::bFreeCam)
            {
                CPlayerPed* shooterPed = (CPlayerPed*)shooter;
                Find3rdPersonCamTargetVectorFromCachedVectors(1.0f, *fireSource, source, target, shooterPed->m_cachedCamSource, shooterPed->m_cachedCamFront, shooterPed->m_cachedCamUp);
                Left = CrossProduct(shooterPed->m_cachedCamFront, shooterPed->m_cachedCamUp);
            }
            else
#endif
            {
                TheCamera.Find3rdPersonCamTargetVector(1.0f, *fireSource, source, target);
                Left = CrossProduct(TheCamera.Cams[TheCamera.ActiveCam].Front, TheCamera.Cams[TheCamera.ActiveCam].Up);
            }

            float f = (i - (shootsAtOnce / 2)) * angleBetweenTwoShot;
            target = f * Left + target - source;
            target *= info->m_fRange;
            target += source;
            CWorld::bIncludeCarTyres = true;
            CWorld::bIncludeBikers = true;
            CWorld::bIncludeDeadPeds = true;
            ProcessLineOfSight(source, target, point, victim, type, shooter, true, true, true, true, true, false, false, true);
            CWorld::bIncludeDeadPeds = false;
            CWorld::bIncludeCarTyres = false;
        }
        else
        {
            target = *fireSource;
            target.x += shootRot.x * info->m_fRange;
            target.y += shootRot.y * info->m_fRange;

            if (shooter->IsPed())
            {
                CPed* shooterPed = (CPed*)shooter;

                if (shooterPed->m_pPointGunAt == nil)
                    DoDoomAiming(shooter, fireSource, &target);
                else
                {
                    CVector pos;
                    if (shooterPed->m_pPointGunAt->IsPed())
                    {
                        ((CPed*)shooterPed->m_pPointGunAt)->m_pedIK.GetComponentPosition(pos, PED_MID);
                    }
                    else
                    {
                        pos = ((CPed*)shooterPed->m_pPointGunAt)->GetPosition();
                    }

                    float distToTarget = (pos - (*fireSource)).Magnitude2D();
                    target.z += info->m_fRange / distToTarget * (pos.z - target.z);
                }
            }
            if (shooter == FindPlayerPed())
                CWorld::bIncludeDeadPeds = true;

            CWorld::bIncludeBikers = true;
            ProcessLineOfSight(*fireSource, target, point, victim, type, shooter, true, true, true, true, true, false, false, true);
            CWorld::bIncludeDeadPeds = false;
        }
        CWorld::bIncludeBikers = false;

        if (victim)
        {
            CGlass::WasGlassHitByBullet(victim, point.point);
            CWeapon::BlowUpExplosiveThings(victim);
            if (i == checkObstacleOnShootNo)
            {
                if (shooter)
                {
                    if (shooter->IsPed() && !((CPed*)shooter)->IsPlayer())
                    {
                        CPed* shooterPed = (CPed*)shooter;
                        CEntity* guyWePointGun = shooterPed->m_pPointGunAt;
                        if (guyWePointGun)
                        {
                            if (victim != guyWePointGun)
                            {
                                float distWithAim = (guyWePointGun->GetPosition() - shooter->GetPosition()).Magnitude();
                                float distWithBullet = (point.point - shooter->GetPosition()).Magnitude();
                                if (distWithAim > 0.1f && distWithBullet > 0.1f)
                                {
                                    // Normalize
                                    CVector aimDir = (guyWePointGun->GetPosition() - shooter->GetPosition()) * (1.0f / distWithAim);
                                    CVector bulletDir = (point.point - shooter->GetPosition()) * (1.0f / distWithBullet);

                                    float dotProd = DotProduct(aimDir, bulletDir);
                                    float aimAndBulletAngle;
                                    if (dotProd <= 0.35f)
                                        aimAndBulletAngle = PI;
                                    else
                                        aimAndBulletAngle = Acos(dotProd);

                                    if (aimAndBulletAngle <= DEGTORAD(45.0f) && (aimAndBulletAngle <= DEGTORAD(15.0f) || distWithBullet / distWithAim >= 0.75f) && distWithBullet / distWithAim >= 0.99f)
                                    {
                                        shooterPed->bObstacleShowedUpDuringKillObjective = false;
                                        shooterPed->m_shotTime = 0;
                                    }
                                    else
                                    {
                                        shooterPed->bObstacleShowedUpDuringKillObjective = true;
                                        shooterPed->m_shootTimer = 0;
                                        shooterPed->m_shotTime = CTimer::GetTimeInMilliseconds();
                                        if (distWithAim < 10.0f)
                                            shooterPed->SetAttackTimer(1500);
                                        else
                                            shooterPed->SetAttackTimer(3000);
                                    }
                                }
                            }
                        }
                    }
                }
            }
            CBulletTraces::AddTrace(fireSource, &point.point, type, shooter);

            if (victim->IsPed())
            {
                CPed* victimPed = (CPed*)victim;
                if (!victimPed->DyingOrDead() && victim != shooter)
                {
                    bool cantStandup = true;

                    CVector pos = victimPed->GetPosition();

                    CVector2D posOffset((*fireSource).x - pos.x, (*fireSource).y - pos.y);
                    int32 localDir = victimPed->GetLocalDirection(posOffset);

                    victimPed->ReactToAttack(FindPlayerPed());

                    posOffset.Normalise();

                    if (victimPed->m_getUpTimer > (CTimer::GetTimeInMilliseconds() - 3000) ||
                        !victimPed->bCanBeShotInVehicle)
                        cantStandup = false;

                    if (victimPed->bIsStanding && cantStandup)
                    {
                        victimPed->bIsStanding = false;

                        victimPed->ApplyMoveForce(posOffset.x * -6.0f, posOffset.y * -6.0f, 5.0f);
                    }
                    else
                        victimPed->ApplyMoveForce(posOffset.x * -2.0f, posOffset.y * -2.0f, 0.0f);

                    if (cantStandup)
                        victimPed->SetFall(1500, AnimationId(ANIM_STD_HIGHIMPACT_FRONT + localDir), false);

                    victimPed->InflictDamage(shooter, type, info->m_nDamage, (ePedPieceTypes)point.pieceB, localDir);

                    if (victimPed->m_nPedType == PEDTYPE_COP)
                        CEventList::RegisterEvent(EVENT_SHOOT_COP, EVENT_ENTITY_PED, victim, (CPed*)shooter, 10000);
                    else
                        CEventList::RegisterEvent(EVENT_SHOOT_PED, EVENT_ENTITY_PED, victim, (CPed*)shooter, 10000);

                    if (CGame::nastyGame)
                    {
                        uint8 bloodAmount = 8;
                        if (IsShotgun(type))
                            bloodAmount = 32;

                        CVector dir = (point.point - victim->GetPosition()) * 0.01f;
                        dir.z = 0.01f;

                        if (victimPed->GetIsOnScreen())
                        {
                            for (uint8 i = 0; i < bloodAmount; i++)
                                CParticle::AddParticle(PARTICLE_BLOOD_SMALL, point.point, dir);
                        }
                    }
                }
                else
                {
                    if (CGame::nastyGame)
                    {
                        CVector dir = (point.point - victim->GetPosition()) * 0.01f;
                        dir.z = 0.01f;

                        if (victimPed->GetIsOnScreen())
                        {
                            for (uint8 i = 0; i < 8; i++)
                                CParticle::AddParticle(PARTICLE_BLOOD_SMALL, point.point + CVector(0.0f, 0.0f, 0.15f), dir);
                        }
                        if (victimPed->Dead())
                        {
                            CAnimBlendAssociation* hitAssoc;
                            if (RpAnimBlendClumpGetFirstAssociation(victimPed->GetClump(), ASSOC_FRONTAL))
                            {
                                hitAssoc = victimPed->BlendAnimation(victimPed->GetClump(), ASSOCGRP_STD, ANIM_STD_HIT_FLOOR_FRONT, 8.0f);
                            }
                            else
                            {
                                hitAssoc = victimPed->BlendAnimation(victimPed->GetClump(), ASSOCGRP_STD, ANIM_STD_HIT_FLOOR, 8.0f);
                            }
                            if (hitAssoc)
                            {
                                hitAssoc->SetCurrentTime(0.0f);
                                hitAssoc->SetRun();
                                hitAssoc->flags &= ~ASSOC_DELETEFADEDOUT;
                            }
                        }
                    }
                }
            }
            else
            {
                switch (victim->GetType())
                {
                    case ENTITY_TYPE_VEHICLE:
                    {
                        if (point.pieceB >= CAR_PIECE_WHEEL_LF && point.pieceB <= CAR_PIECE_WHEEL_RR)
                        {
                            ((CVehicle*)victim)->BurstTyre(point.pieceB, true);

                            for (int32 i = 0; i < 4; i++)
                                CParticle::AddParticle(PARTICLE_BULLETHIT_SMOKE, point.point, point.normal * 0.05f);
                        }
                        else
                        {
                            ((CVehicle*)victim)->InflictDamage(shooter, type, info->m_nDamage);

                            for (int32 i = 0; i < 16; i++)
                                CParticle::AddParticle(PARTICLE_SPARK, point.point, point.normal * 0.05f);

#ifndef FIX_BUGS
                            CVector dist = point.point - (*fireSource);
                            CVector offset = dist - Max(0.2f * dist.Magnitude(), 2.0f) * CVector(shootRot.x, shootRot.y, 0.0f);
                            CVector smokePos = *fireSource + offset;
#else
                            CVector smokePos = point.point;
#endif

                            CParticle::AddParticle(PARTICLE_BULLETHIT_SMOKE, smokePos, CVector(0.0f, 0.0f, 0.0f));
                        }
                        break;
                    }

                    case ENTITY_TYPE_BUILDING:
                    case ENTITY_TYPE_EMPIRE:
                    case ENTITY_TYPE_OBJECT:
                    {
                        for (int32 i = 0; i < 16; i++)
                            CParticle::AddParticle(PARTICLE_SPARK, point.point, point.normal * 0.05f);

#ifndef FIX_BUGS
                        CVector dist = point.point - (*fireSource);
                        CVector offset = dist - Max(0.2f * dist.Magnitude(), 2.0f) * CVector(shootRot.x, shootRot.y, 0.0f);
                        CVector smokePos = *fireSource + offset;
#else
                        CVector smokePos = point.point;
#endif

                        smokePos.x += CGeneral::GetRandomNumberInRange(-0.2f, 0.2f);
                        smokePos.y += CGeneral::GetRandomNumberInRange(-0.2f, 0.2f);
                        smokePos.z += CGeneral::GetRandomNumberInRange(-0.2f, 0.2f);

                        CParticle::AddParticle(PARTICLE_BULLETHIT_SMOKE, smokePos, CVector(0.0f, 0.0f, 0.0f));

                        if (victim->IsObject())
                        {
                            CObject* victimObject = (CObject*)victim;

                            if (!victimObject->bInfiniteMass)
                            {
                                if (victimObject->GetIsStatic() && victimObject->m_fUprootLimit <= 0.0f)
                                {
                                    victimObject->SetIsStatic(false);
                                    victimObject->AddToMovingList();
                                }

                                if (!victimObject->GetIsStatic())
                                {
                                    CVector moveForce = point.normal * -5.0f;
                                    victimObject->ApplyMoveForce(moveForce.x, moveForce.y, moveForce.z);
                                }
                            }

                            if (!victimObject->bBulletProof)
                                victimObject->ObjectDamage(50.0f);
                        }

                        break;
                    }
                    default:
                        break;
                }
            }

            switch (victim->GetType())
            {
                case ENTITY_TYPE_BUILDING:
                case ENTITY_TYPE_EMPIRE:
                {
                    PlayOneShotScriptObject(SCRIPT_SOUND_BULLET_HIT_GROUND_1, point.point);
                    break;
                }
                case ENTITY_TYPE_VEHICLE:
                {
                    if (!statUpdated)
                    {
                        CStats::BulletsThatHit++;
                        statUpdated = true;
                    }
                    DMAudio.PlayOneShot(((CPhysical*)victim)->m_audioEntityId, SOUND_WEAPON_HIT_VEHICLE, 1.0f);
                    break;
                }
                case ENTITY_TYPE_PED:
                {
                    if (!statUpdated)
                    {
                        CStats::BulletsThatHit++;
                        statUpdated = true;
                    }
                    DMAudio.PlayOneShot(((CPhysical*)victim)->m_audioEntityId, SOUND_WEAPON_HIT_PED, 1.0f);
                    ((CPed*)victim)->Say(SOUND_PED_BULLET_HIT);
                    break;
                }
                case ENTITY_TYPE_OBJECT:
                {
                    if (!statUpdated)
                    {
                        CStats::BulletsThatHit++;
                        statUpdated = true;
                    }
                    PlayOneShotScriptObject(SCRIPT_SOUND_BULLET_HIT_GROUND_2, point.point);
                    break;
                }
                case ENTITY_TYPE_DUMMY:
                {
                    PlayOneShotScriptObject(SCRIPT_SOUND_BULLET_HIT_GROUND_3, point.point);
                    break;
                }
                default:
                    break;
            }
        }
        else
        {
            CVector traceTarget = *fireSource;
            traceTarget += (target - (*fireSource)) * Min(info->m_fRange, 30.0f) / info->m_fRange;
            CBulletTraces::AddTrace(fireSource, &traceTarget, type, shooter);
        }
    }
}

bool CWeapon::FireProjectile(CEntity* shooter, CVector* fireSource, float power)
{
    ASSERT(shooter != nil);
    ASSERT(fireSource != nil);

    CVector source, target;
    eWeaponType projectileType = m_eWeaponType;

    bool bHasQuadDamage = false;
    if (shooter == FindPlayerPed() && FindPlayerPed()->HasQuadDamage()) {
        bHasQuadDamage = true;
    }

    if (m_eWeaponType == WEAPONTYPE_ROCKETLAUNCHER)
    {
        source = *fireSource;
        projectileType = WEAPONTYPE_ROCKET;

        if (shooter->IsPed() && ((CPed*)shooter)->IsPlayer())
        {
            int16 mode = TheCamera.Cams[TheCamera.ActiveCam].Mode;
            if (!(mode == CCam::MODE_M16_1STPERSON ||
                mode == CCam::MODE_SNIPER ||
                mode == CCam::MODE_ROCKETLAUNCHER ||
                mode == CCam::MODE_M16_1STPERSON_RUNABOUT ||
                mode == CCam::MODE_SNIPER_RUNABOUT ||
                mode == CCam::MODE_ROCKETLAUNCHER_RUNABOUT))
            {
                return false;
            }

            *fireSource += TheCamera.Cams[TheCamera.ActiveCam].Front;
        }
        else
            *fireSource += shooter->GetForward();

        target = *fireSource;
    }
    else
    {
        float dot = DotProduct(*fireSource - shooter->GetPosition(), shooter->GetForward());

        if (dot < 0.3f)
            *fireSource += (0.3f - dot) * shooter->GetForward();

        target = *fireSource;

        if (target.z - shooter->GetPosition().z > 0.0f)
            target += 0.6f * shooter->GetForward();

        source = *fireSource - shooter->GetPosition();

        source = *fireSource - DotProduct(source, shooter->GetForward()) * shooter->GetForward();
    }

    if (!CWorld::GetIsLineOfSightClear(source, target, true, true, false, true, false, false, false))
    {
        if (m_eWeaponType != WEAPONTYPE_GRENADE)
            CProjectileInfo::RemoveNotAdd(shooter, projectileType, *fireSource);
        else
        {
            if (shooter->IsPed())
            {
                source = shooter->GetPosition() - shooter->GetForward();
                source.z -= 0.4f;

                if (!CWorld::TestSphereAgainstWorld(source, 0.5f, nil, false, false, true, false, false, false, false))
                    CProjectileInfo::AddProjectile(shooter, WEAPONTYPE_GRENADE, source, 0.0f, bHasQuadDamage);
                else
                    CProjectileInfo::RemoveNotAdd(shooter, WEAPONTYPE_GRENADE, *fireSource);
            }
        }
    }
    else
        CProjectileInfo::AddProjectile(shooter, projectileType, *fireSource, power, bHasQuadDamage);


    CWorld::pIgnoreEntity = nil;

    if (shooter->IsPed())
        CEventList::RegisterEvent(EVENT_GUNSHOT, EVENT_ENTITY_PED, shooter, (CPed*)shooter, 1000);
    else if (shooter->IsVehicle() && ((CVehicle*)shooter)->pDriver)
        CEventList::RegisterEvent(EVENT_GUNSHOT, EVENT_ENTITY_VEHICLE, shooter, ((CVehicle*)shooter)->pDriver, 1000);

    return true;
}

// VCS: done
void CWeapon::GenerateFlameThrowerParticles(CVector pos, CVector dir)
{
    CParticle::AddParticle(PARTICLE_THROWN_FLAME, pos, CVector(0.0f, 0.0f, 0.0f), nil, 0.0f, 0, CGeneral::GetRandomNumberInRange(0, 359), 0, 100);

    CVector flamePos = pos + dir;
    CWeaponEffects::AddFlame(pos, dir);

    dir *= 0.7f;
    CParticle::AddParticle(PARTICLE_THROWN_FLAME, flamePos, dir, nil, 0.0f, 0, CGeneral::GetRandomNumberInRange(-5, 5) + 90, 0, 600);

    dir *= 0.7f;
    CParticle::AddParticle(PARTICLE_THROWN_FLAME, flamePos, dir, nil, 0.0f, 0, CGeneral::GetRandomNumberInRange(-5, 5) + 90, 0, 600);

    dir *= 0.7f;
    CParticle::AddParticle(PARTICLE_THROWN_FLAME, flamePos, dir, nil, 0.0f, 0, CGeneral::GetRandomNumberInRange(-5, 5) + 90, 0, 600);

    dir *= 0.7f;
    CParticle::AddParticle(PARTICLE_THROWN_FLAME, flamePos, dir, nil, 0.0f, 0, CGeneral::GetRandomNumberInRange(-5, 5) + 90, 0, 600);

    dir *= 0.7f;
    CParticle::AddParticle(PARTICLE_THROWN_FLAME, flamePos, dir, nil, 0.0f, 0, CGeneral::GetRandomNumberInRange(-5, 5) + 90, 0, 600);
}

// VCS: done
bool CWeapon::FireAreaEffect(CEntity* shooter, CVector* fireSource)
{
    ASSERT(shooter != nil);
    ASSERT(fireSource != nil);

    CWeaponInfo* info = GetInfo();

    CVector source = *fireSource;
    float heading = RADTODEG(shooter->GetForward().Heading());

    CVector target;
    CVector dir;

#ifdef FIX_BUGS
    if (shooter == FindPlayerPed() && (TheCamera.Cams[0].Using3rdPersonMouseCam() ||
        (shooter->IsPed() && ((CPed*)shooter)->IsPlayer() && ((CPlayerPed*)shooter)->bFreeAimingActive)))
#else
    if (shooter == FindPlayerPed() && (TheCamera.Cams[0].Using3rdPersonMouseCam() || ((CPlayerPed*)shooter)->bFreeAimingActive))
#endif
    {
#ifdef FREE_CAM2
        if (CCamera::bFreeCam)
        {
            CPlayerPed* shooterPed = (CPlayerPed*)shooter;
            Find3rdPersonCamTargetVectorFromCachedVectors(info->m_fRange, *fireSource, source, target, shooterPed->m_cachedCamSource, shooterPed->m_cachedCamFront, shooterPed->m_cachedCamUp);
        }
        else
#endif
        {
            TheCamera.Find3rdPersonCamTargetVector(info->m_fRange, *fireSource, source, target);
        }
        float norm = (1.0f / info->m_fRange);
        dir = (target - source) * norm;
    }
    else
    {
        if (shooter->IsPed() && ((CPed*)shooter)->m_pPointGunAt)
        {
            CEntity* pTarget = ((CPed*)shooter)->m_pPointGunAt;
            if (pTarget->IsPed())
            {
                ((CPed*)pTarget)->m_pedIK.GetComponentPosition(dir, PED_MID);
                dir -= shooter->GetPosition();
            }
            else
            {
                dir = pTarget->GetPosition() - shooter->GetPosition();
            }
            dir.Normalise();
            dir *= 0.5f;
        }
        else
        {
            float angle = DEGTORAD(heading);
            dir = CVector(-Sin(angle) * 0.5f, Cos(angle) * 0.5f, 0.0f);
        }
        target = *fireSource + dir;
    }

    CShotInfo::AddShot(shooter, m_eWeaponType, *fireSource, target);
    CWeapon::GenerateFlameThrowerParticles(*fireSource, dir);

#ifdef GTA_NETWORK
    if (gIsMultiplayerGame)
    {
        cMultiGame& Game = cMultiGame::Instance();
        net::pckt_fire_area_effect packet{};
        packet.pckt_size = sizeof(net::pckt_fire_area_effect);
        packet.pckt_id = gtMP_PacketIDs.fire_area_effect.pckt_id;
        packet.weapon_type = m_eWeaponType;
        packet.fire_source = source;
        packet.target = target;
        packet.direction = dir;
        packet.shooter_id = Game.GetElementFromEntity(shooter)->GetID();
        Game.SendMessage(packet, BROADCAST_PEER_GROUPID);
    }
#endif

    if (shooter == FindPlayerPed())
    {
        for (int32 i = 0; i < FindPlayerPed()->m_numNearPeds; i++)
        {
            if (FindPlayerPed()->m_nearPeds[i]->CharCreatedBy == RANDOM_CHAR)
            {
                if (FindPlayerPed()->m_nearPeds[i]->IsPedInControl() && FindPlayerPed()->m_nearPeds[i]->m_nPedState != PED_FLEE_ENTITY)
                    FindPlayerPed()->m_nearPeds[i]->SetFlee(shooter, 10000);
            }
        }
    }

    return true;
}

// VCS: done
bool CWeapon::LaserScopeDot(CVector* pOutScreenCoords, float* pOutSize)
{
    CWeaponInfo* info = GetInfo();

    float range = info->m_fRange;

    CVector source, target;
    CEntity* foundEnt = nil;
    CColPoint foundCol;

    source = 0.5f * TheCamera.Cams[TheCamera.ActiveCam].Front + TheCamera.Cams[TheCamera.ActiveCam].Source;
    target = TheCamera.Cams[TheCamera.ActiveCam].Front;
    target.Normalise();
    target *= range;
    target += source;

#ifdef FIX_BUGS
    // In the new VCS code, ProcessLineOfSight (specifically Process_M16_1stPerson) returns a CPlayerPed as a result,
    //CalcScreenCoors and RegisterCorona are not called. To address this, the Leeds team implemented a workaround for the fake crosshair
    CWorld::pIgnoreEntity = TheCamera.Cams[TheCamera.ActiveCam].CamTargetEntity;
#endif
    if (CWorld::ProcessLineOfSight(source, target, foundCol, foundEnt, true, true, true, true, false, false, false, false, false))
    {
        CVector pos = foundCol.point;
        float w, h;

        if (CSprite::CalcScreenCoors(pos, pOutScreenCoords, &w, &h, true))
        {
#ifdef FIX_BUGS
            CWorld::pIgnoreEntity = nil;
#endif
            const float maxW = 125.0f;
            *pOutSize = LASER_SCOPE_DOT_MAX_SIZE - (1.0f - Min(w, maxW) / maxW) * (LASER_SCOPE_DOT_MAX_SIZE - LASER_SCOPE_DOT_MIN_SIZE);

            //*pOutSize = 8.0f - (1.0f - Min(w, 125.0f) / 125.0f) * 5.0f;
            //*pOutSize = 3.0f + Min(w, 125.0f) * 0.04f;
            //*pOutSize = w / 20.0f; // ~  0.4 - 18.3 in VC
            CCoronas::RegisterCorona((uintptr)this + 7, 128, 0, 0, 255, CVector(foundCol.point), 1.2f, 50.0f, CCoronas::TYPE_STAR, CCoronas::FLARE_NONE,
                CCoronas::REFLECTION_ON, CCoronas::LOSCHECK_OFF, CCoronas::STREAK_ON, 0.0f);

            return true;
        }
    }

#ifdef FIX_BUGS
    CWorld::pIgnoreEntity = nil;
#endif

    return false;
}

bool CWeapon::FireSniper(CEntity* shooter)
{
    ASSERT(shooter != nil);

    bool bHasQuadDamage = false;
    if (shooter == FindPlayerPed() && FindPlayerPed()->HasQuadDamage()) {
        bHasQuadDamage = true;
    }

    if ((CEntity*)FindPlayerPed() == shooter)
    {
        int16 mode = TheCamera.Cams[TheCamera.ActiveCam].Mode;
        if (!(mode == CCam::MODE_M16_1STPERSON ||
            mode == CCam::MODE_SNIPER ||
            mode == CCam::MODE_CAMERA ||
            mode == CCam::MODE_ROCKETLAUNCHER ||
            mode == CCam::MODE_M16_1STPERSON_RUNABOUT ||
            mode == CCam::MODE_SNIPER_RUNABOUT ||
            mode == CCam::MODE_ROCKETLAUNCHER_RUNABOUT))
        {
            return false;
        }
    }

#ifdef SECUROM
    if (sniperPirateCheck)
    {
        // if not pirated game
        // sniperPirateCheck = 0;
    }
#endif

#ifndef FIX_BUGS
    CWeaponInfo* info = GetInfo(); // unused
#endif

    CCam* cam = &TheCamera.Cams[TheCamera.ActiveCam];
    ASSERT(cam != nil);

    CVector source = cam->Source;
    CVector dir = cam->Front;

    if (DotProduct(dir, CVector(0.0f, -0.9894f, 0.145f)) > 0.997f)
        CCoronas::MoonSize = (CCoronas::MoonSize + 1) & 7;

    dir.Normalise();
    dir *= 16.0f;

#ifdef SECUROM
    if (sniperPirateCheck)
        return true;
#endif

    CBulletInfo::AddBullet(shooter, m_eWeaponType, source, dir, bHasQuadDamage);

    if (shooter == FindPlayerPed())
    {
        CPad::GetPad(0)->StartShake_Distance(240, 128,
            FindPlayerPed()->GetPosition().x,
            FindPlayerPed()->GetPosition().y,
            FindPlayerPed()->GetPosition().z);

        CParticle::HandleShootableBirdsStuff(shooter, source);

        CamShakeNoPos(&TheCamera, 0.2f);
    }

    if (shooter->IsPed())
        CEventList::RegisterEvent(EVENT_GUNSHOT, EVENT_ENTITY_PED, shooter, (CPed*)shooter, 1000);
    else if (shooter->IsVehicle() && ((CVehicle*)shooter)->pDriver)
        CEventList::RegisterEvent(EVENT_GUNSHOT, EVENT_ENTITY_VEHICLE, shooter, ((CVehicle*)shooter)->pDriver, 1000);

#ifdef GTA_NETWORK
    if (gIsMultiplayerGame)
    {
        cMultiGame& Game = cMultiGame::Instance();
        net::pckt_fire_sniper packet{};
        packet.pckt_size = sizeof(net::pckt_fire_sniper);
        packet.pckt_id = gtMP_PacketIDs.fire_sniper.pckt_id;
        packet.weapon_type = m_eWeaponType;
        packet.fire_source = source;
        packet.target = dir;
        packet.shooter_id = Game.GetElementFromEntity(shooter)->GetID();
        Game.SendMessage(packet, BROADCAST_PEER_GROUPID);
    }
#endif

    return true;
}

bool CWeapon::TakePhotograph(CEntity* shooter)
{
    if (TheCamera.Cams[TheCamera.ActiveCam].Mode != CCam::MODE_CAMERA)
        return false;

    CSpecialFX::bSnapShotActive = true;
    CSpecialFX::SnapShotFrames = 0;
    AudioManager.DirectlyEnqueueSample(SFX_CAMERA, 0, 0, 1, 22050, 127, 20, 0);

    bPhotographHasBeenTaken = true;
    CStats::PhotosTaken++;

    CVector camPos = TheCamera.GetPosition();
    CVector camForward = TheCamera.GetForward();

    // Process Peds
    for (int32 i = CPools::GetPedPool()->GetSize() - 1; i >= 0; i--)
    {
        CPed* ped = CPools::GetPedPool()->GetSlot(i);
        if (!ped)
            continue;

        CVector pedPos = ped->GetPosition();
        if ((pedPos - camPos).Magnitude() >= 125.0f)
            continue;

        RwV3d screenPos;
        float w, h;
        CVector checkPos = pedPos + CVector(0.0f, 0.0f, 0.8f);
        if (CSprite::CalcScreenCoors(checkPos, &screenPos, &w, &h, false))
        {
            if (screenPos.x > SCREEN_WIDTH * 0.1f && screenPos.x < SCREEN_WIDTH * 0.9f &&
                screenPos.y > SCREEN_HEIGHT * 0.1f && screenPos.y < SCREEN_HEIGHT * 0.9f)
            {
                CColPoint colPoint;
                CEntity* hitEntity = nil;
                CVector rayStart = camPos + camForward * 2.0f;

                if (!CWorld::ProcessLineOfSight(rayStart, checkPos, colPoint, hitEntity, true, true, true, true, true, false, false, false) || hitEntity == shooter)
                {
                    ped->bHasBeenPhotographed = true;
                }
            }
        }
    }

    // Process Vehicles
    for (int32 i = CPools::GetVehiclePool()->GetSize() - 1; i >= 0; i--)
    {
        CVehicle* veh = CPools::GetVehiclePool()->GetSlot(i);
        if (!veh)
            continue;

        CVector vehPos = veh->GetPosition();
        if ((vehPos - camPos).Magnitude() >= 125.0f)
            continue;

        RwV3d screenPos;
        float w, h;
        CVector checkPos = vehPos + CVector(0.0f, 0.0f, 0.8f);
        if (CSprite::CalcScreenCoors(checkPos, &screenPos, &w, &h, false))
        {
            if (screenPos.x > SCREEN_WIDTH * 0.1f && screenPos.x < SCREEN_WIDTH * 0.9f &&
                screenPos.y > SCREEN_HEIGHT * 0.1f && screenPos.y < SCREEN_HEIGHT * 0.9f)
            {
                CColPoint colPoint;
                CEntity* hitEntity = nil;
                CVector rayStart = camPos + camForward * 2.0f;

                if (!CWorld::ProcessLineOfSight(rayStart, checkPos, colPoint, hitEntity, true, true, true, true, true, false, false, false) || hitEntity == shooter)
                {
                    veh->bHasBeenPhotographed = true;
                }
            }
        }
    }

    return true;
}

bool CWeapon::FireM16_1stPerson(CEntity* shooter)
{
    ASSERT(shooter != nil);

    int16 mode = TheCamera.Cams[TheCamera.ActiveCam].Mode;

    if (!(mode == CCam::MODE_M16_1STPERSON ||
        mode == CCam::MODE_SNIPER ||
        mode == CCam::MODE_CAMERA ||
        mode == CCam::MODE_ROCKETLAUNCHER ||
        mode == CCam::MODE_M16_1STPERSON_RUNABOUT ||
        mode == CCam::MODE_SNIPER_RUNABOUT ||
        mode == CCam::MODE_ROCKETLAUNCHER_RUNABOUT ||
        mode == CCam::MODE_HELICANNON_1STPERSON))
    {
        return false;
    }

    CWeaponInfo* info = GetInfo();

    CWorld::bIncludeCarTyres = true;
    CWorld::bIncludeBikers = true;

    CColPoint point;
    CEntity* victim;

    CWorld::pIgnoreEntity = shooter;
    CWorld::bIncludeDeadPeds = true;

    CCam* cam = &TheCamera.Cams[TheCamera.ActiveCam];
    ASSERT(cam != nil);

    CVector source = cam->Source;
    CVector target = cam->Front * info->m_fRange + source;

    if (ProcessLineOfSight(source, target, point, victim, m_eWeaponType, shooter, true, true, true, true, true, true, false, true))
    {
        CheckForShootingVehicleOccupant(&victim, &point, m_eWeaponType, source, target);
    }
    CWorld::pIgnoreEntity = nil;
    CWorld::bIncludeDeadPeds = false;
    CWorld::bIncludeBikers = false;
    CWorld::bIncludeCarTyres = false;

    CVector2D front(cam->Front.x, cam->Front.y);
    front.Normalise();

    DoBulletImpact(shooter, victim, &source, &target, &point, front);

    CVector bulletPos;

    if (CHeli::TestBulletCollision(&source, &target, &bulletPos, (m_eWeaponType == WEAPONTYPE_M60 || m_eWeaponType == WEAPONTYPE_HELICANNON ? 20 : 4)))
    {
        for (int32 i = 0; i < 16; i++)
            CParticle::AddParticle(PARTICLE_SPARK, bulletPos, CVector(0.0f, 0.0f, 0.0f));
    }

    if (shooter == FindPlayerPed())
    {
        float mult;
        switch (m_eWeaponType)
        {
            case WEAPONTYPE_M4:
                mult = 0.0003f;
                break;
            case WEAPONTYPE_RUGER:
                mult = 0.00015f;
                break;
            case WEAPONTYPE_HELICANNON:
            case WEAPONTYPE_M60:
                mult = 0.0003f;
                break;
            default:
                mult = 0.0002f;
                break;
        }

        if (FindPlayerPed()->bIsDucking || FindPlayerPed()->m_attachedTo)
            mult *= 0.3f;

        TheCamera.Cams[TheCamera.ActiveCam].Beta += float((CGeneral::GetRandomNumber() & 127) - 64) * mult;
        TheCamera.Cams[TheCamera.ActiveCam].Alpha += float((CGeneral::GetRandomNumber() & 127) - 64) * mult;

        // yes, double
        double notFiringRate = (20.0 - info->m_nFiringRate) / 80.0;
        double raisedNotFiringRate = Max(1.0, Max(0.0, notFiringRate));

        uint8 shakeFreq = 80.0 * raisedNotFiringRate + 130.0;
        CPad::GetPad(0)->StartShake(20000.0f * CTimer::GetTimeStep() / shakeFreq, shakeFreq);
    }

    return true;
}

bool CWeapon::FireInstantHitFromCar(CVehicle* shooter, bool left, bool right)
{
    CWeaponInfo* info = GetInfo();

    CVehicleModelInfo* modelInfo = shooter->GetModelInfo();

    CVector source, target;

    bool bQuadDamage = false;
    if (shooter->pDriver && shooter->pDriver == FindPlayerPed() && FindPlayerPed()->HasQuadDamage())
        bQuadDamage = true;

#ifdef GTA_NETWORK
    sPed* pMgPed = nil;
    sVehicle* pMgVeh = nil;
#endif
    if (shooter->IsBike() || shooter->IsQuad() || shooter->IsJetski() || shooter->IsBmx())
    {
        if (shooter->pDriver)
        {
            source = info->m_vecFireOffset;

            shooter->pDriver->TransformToNode(source, PED_HANDR);
            source += CTimer::GetTimeStep() * shooter->m_vecMoveSpeed;

            if (left)
                target = source - info->m_fRange * shooter->GetRight();
            else if (right)
                target = source + info->m_fRange * shooter->GetRight();
            else
                target = source + info->m_fRange * shooter->GetForward();
        }
        else if (left)
        {
            source = shooter->GetMatrix() * CVector(-shooter->GetColModel()->boundingBox.max.x + -0.25f,
                                                float(CGeneral::GetRandomNumber() & 255) * 0.001f + modelInfo->GetFrontSeatPosn().y - 0.05f,
                                                modelInfo->GetFrontSeatPosn().z + 0.63f);
            source += CTimer::GetTimeStep() * shooter->m_vecMoveSpeed;


            target = shooter->GetMatrix() * CVector(-info->m_fRange,
                                                modelInfo->GetFrontSeatPosn().y,
                                                modelInfo->GetFrontSeatPosn().z + 0.6f);
        }
        else if (right)
        {
            source = shooter->GetMatrix() * CVector(shooter->GetColModel()->boundingBox.max.x + 0.25f,
                                                float(CGeneral::GetRandomNumber() & 255) * 0.001f + modelInfo->GetFrontSeatPosn().y - 0.18f,
                                                modelInfo->GetFrontSeatPosn().z + 0.52f);
            source += CTimer::GetTimeStep() * shooter->m_vecMoveSpeed;

            target = shooter->GetMatrix() * CVector(info->m_fRange,
                                                modelInfo->GetFrontSeatPosn().y,
                                                modelInfo->GetFrontSeatPosn().z + 0.5f);
        }
        else
        {
            source = shooter->GetMatrix() * CVector(float(CGeneral::GetRandomNumber() & 255) * 0.001f + -0.4f,
                                                modelInfo->GetFrontSeatPosn().y + shooter->GetColModel()->boundingBox.max.y + 0.2f,
                                                modelInfo->GetFrontSeatPosn().z + 0.55f);
            source += CTimer::GetTimeStep() * shooter->m_vecMoveSpeed;

            target = shooter->GetMatrix() * CVector(0.0f,
                                                info->m_fRange,
                                                modelInfo->GetFrontSeatPosn().z + 0.5f);
        }
    }
    else
    {
        if (left)
            source = info->m_vecFireOffset;
        else
        {
            source = 1.8f * info->m_vecFireOffset;
            source.z -= 0.1f;
        }

        shooter->pDriver->TransformToNode(source, PED_HANDR);
        source += CTimer::GetTimeStep() * shooter->m_vecMoveSpeed;

        if (left)
            target = source - info->m_fRange * shooter->GetRight();
        else
            target = source + info->m_fRange * shooter->GetRight();
    }
    
    target += CVector(float(CGeneral::GetRandomNumber() & 255) * 0.01f - 1.28f,
        float(CGeneral::GetRandomNumber() & 255) * 0.01f - 1.28f,
        float(CGeneral::GetRandomNumber() & 255) * 0.01f - 1.28f);

    DoDriveByAutoAiming(FindPlayerPed(), shooter, &source, &target);


    CEventList::RegisterEvent(EVENT_GUNSHOT, EVENT_ENTITY_PED, FindPlayerPed(), FindPlayerPed(), 1000);

    CVector muzzleDir = source - target;
    muzzleDir.Normalise();

    if (TheCamera.GetLookingLRBFirstPerson())
    {
        CMuzzleFlashes::RegisterOne(source, muzzleDir, MUZZLE_FLASH_FROM_CAR);
    }
    else if (!TheCamera.GetLookingForwardFirstPerson())
    {
        CMuzzleFlashes::RegisterOne(source, muzzleDir, MUZZLE_FLASH_FROM_CAR);
    }

    CEventList::RegisterEvent(EVENT_GUNSHOT, EVENT_ENTITY_VEHICLE, shooter, FindPlayerPed(), 1000);

    CPointLights::AddLight(CPointLights::LIGHT_POINT, source, CVector(0.0f, 0.0f, 0.0f), 5.0f,
        1.0f, 0.8f, 0.0f, CPointLights::FOG_NONE, false);

    CColPoint point;
    CEntity* victim;

    CWorld::bIncludeBikers = true;
    CWorld::pIgnoreEntity = shooter;
    ProcessLineOfSight(source, target, point, victim, m_eWeaponType, shooter, true, true, true, true, true, true, false, true);
    CWorld::pIgnoreEntity = NULL;
    CWorld::bIncludeBikers = false;

    if (!(CTimer::GetFrameCounter() & 3))
        MakePedsJumpAtShot(shooter, &source, &target);

    CVector traceTarget;
    if (victim)
    {
        traceTarget = point.point;

        float heading = CGeneral::GetAngleBetweenPoints(source.x, source.y, target.x, target.y);
        float angle = DEGTORAD(heading);

        CVector2D ahead = CVector2D(-Sin(angle), Cos(angle));
        ahead.Normalise();

#ifdef GTA_NETWORK
        if (victim->GetType() == ENTITY_TYPE_MULTIPLAYER) {
            sElement* pElem = ((cPhysicalMG*)victim)->GetElement().element;
            if (pElem && pElem->HasCapability(sPed::Capability()))
                pMgPed = (sPed*)pElem;
            else if (pElem && pElem->HasCapability(sVehicle::Capability()))
                pMgVeh = (sVehicle*)pElem;
        }
#endif

        // VCS removed
        //DoBulletImpact(shooter, victim, &source, &target, &point, ahead);

        //CVector traceTarget = point.point;
        //CBulletTraces::AddTrace(&source, &traceTarget, m_eWeaponType, shooter);

#ifdef GTA_NETWORK
        if (victim->IsPed() || pMgPed)
#else
        if (victim->IsPed())
#endif
        {
            CPed* victimPed = victim->IsPed() ? (CPed*)victim : nil;

            int32 pedState = PED_NONE;
#ifdef GTA_NETWORK
            pedState = GetPedState((CPed*)victim);
#else
            pedState = victimPed->m_nPedState;
#endif

#ifdef GTA_NETWORK
            if (pedState != PED_DIE && pedState != PED_DEAD) // DyingOrDead
#else
            if (!victimPed->DyingOrDead() && victim != (CEntity*)shooter) // recheck vcs victim != (CEntity*)shooter
#endif
            {
                CVector pos = victimPed->GetPosition();

                CVector2D posOffset(source.x - pos.x, source.y - pos.y);

                float fRotation;
#ifdef GTA_NETWORK
                if (victimPed) {
                    fRotation = victimPed->m_fRotationCur;
                }
                else {
                    fRotation = pMgPed->GetSync().ped->m_fRotationCur;
                }
#else
                fRotation = victimPed->m_fRotationCur;
#endif
                int32 localDir = CPed::GetLocalDirection(posOffset, fRotation);

                if (victimPed)
                {
                    victimPed->ReactToAttack(FindPlayerPed());
                    if (victimPed->CanHitReact())
                    {
                        victimPed->ClearAttackByRemovingAnim();
                        if (!TheAnimManager->IsAnimPlaying(victimPed->GetClump(), AnimationId(ANIM_STD_HITBYGUN_FRONT + localDir)))
                        {
                            CAnimBlendAssociation* asoc = TheAnimManager->AddAnimation(victimPed->GetClump(), ASSOCGRP_STD, AnimationId(ANIM_STD_HITBYGUN_FRONT + localDir));
                            ASSERT(asoc != nil);
                            asoc->blendAmount = 0.0f;
                            asoc->blendDelta = 8.0f;
                        }
                    }
                    int32 damage = bQuadDamage ? Min(4 * info->m_nDamage, 255) : info->m_nDamage;
                    victimPed->InflictDamage(shooter, WEAPONTYPE_UZI_DRIVEBY, 3 * damage, (ePedPieceTypes)point.pieceB, localDir);
                }

                pos.z += 0.8f;
                if (victimPed->GetIsOnScreen() && CGame::nastyGame)
                {
                    for (int32 i = 0; i < 4; i++)
                    {
                        CVector dir;
                        dir.x = CGeneral::GetRandomNumberInRange(-0.1f, 0.1f);
                        dir.y = CGeneral::GetRandomNumberInRange(-0.1f, 0.1f);
                        dir.z = CGeneral::GetRandomNumberInRange(-0.1f, 0.1f);

                        CParticle::AddParticle(PARTICLE_BLOOD, pos, dir);
                    }
                }

                if (victimPed)
                {
                    if (victimPed->m_nPedType == PEDTYPE_COP)
                        CEventList::RegisterEvent(EVENT_SHOOT_COP, EVENT_ENTITY_PED, victimPed, FindPlayerPed(), 10000);
                    else
                        CEventList::RegisterEvent(EVENT_SHOOT_PED, EVENT_ENTITY_PED, victimPed, FindPlayerPed(), 10000);
                }
#ifdef GTA_NETWORK
                else if (pMgPed)
                {
                    cMultiGame& Game = cMultiGame::Instance();
                    net::pckt_shot_ped_from_car packet{};
                    packet.pckt_size = sizeof(net::pckt_shot_ped_from_car);
                    packet.pckt_id = gtMP_PacketIDs.shot_ped_from_car.pckt_id;
                    packet.victim_id = pMgPed->GetID();
                    packet.shooter_id = Game.GetElementFromEntity(shooter)->GetID();
                    int32 damage = bQuadDamage ? Min(4 * info->m_nDamage, 255) : info->m_nDamage;
                    packet.damage = damage;
                    packet.pos = pos;
                    packet.ped_piece = point.pieceB;
                    packet.direction = localDir;
                    Game.SendMessagePriority(packet, pMgPed->GetOwner());
                }
#endif
            }
        }
#ifdef GTA_NETWORK
        else if (victim->IsVehicle() || pMgVeh) {
            CVehicle* veh = victim->IsVehicle() ? (CVehicle*)victim : nil;

            if (pMgVeh)
            {
                cMultiGame& Game = cMultiGame::Instance();
                net::pckt_shot_vehicle packet{};
                packet.pckt_size = sizeof(net::pckt_shot_vehicle);
                packet.pckt_id = gtMP_PacketIDs.shot_vehicle.pckt_id;
                packet.shooter_id = Game.GetElementFromEntity(FindPlayerPed())->GetID(); // not shooter?
                packet.vehicle_id = pMgVeh->GetID();
                int32 damage = bQuadDamage ? Min(4 * info->m_nDamage, 255) : info->m_nDamage;
                packet.damage = damage;
                packet.type = WEAPONTYPE_UZI_DRIVEBY;
                Game.SendMessagePriority(packet, pMgVeh->GetOwner());
            }
            else if (veh) {
                ((CVehicle*)victim)->InflictDamage(FindPlayerPed(), WEAPONTYPE_UZI_DRIVEBY, bQuadDamage ? Min(4 * info->m_nDamage, 255) : info->m_nDamage);
            }
        }
#else
        else if (victim->IsVehicle())
            ((CVehicle*)victim)->InflictDamage(FindPlayerPed(), WEAPONTYPE_UZI_DRIVEBY, info->m_nDamage);
#endif
        else if (!victim->IsMultiplayer())
            CGlass::WasGlassHitByBullet(victim, point.point);


        switch (victim->GetType())
        {
            case ENTITY_TYPE_BUILDING:
            case ENTITY_TYPE_EMPIRE:
            {
                PlayOneShotScriptObject(SCRIPT_SOUND_BULLET_HIT_GROUND_1, point.point);
                break;
            }
            case ENTITY_TYPE_VEHICLE:
            {
                DMAudio.PlayOneShot(((CPhysical*)victim)->m_audioEntityId, SOUND_WEAPON_HIT_VEHICLE, 1.0f);
                break;
            }
            case ENTITY_TYPE_PED:
            {
                DMAudio.PlayOneShot(((CPhysical*)victim)->m_audioEntityId, SOUND_WEAPON_HIT_PED, 1.0f);
                ((CPed*)victim)->Say(SOUND_PED_BULLET_HIT);
                break;
            }
            case ENTITY_TYPE_OBJECT:
            {
                PlayOneShotScriptObject(SCRIPT_SOUND_BULLET_HIT_GROUND_2, point.point);
                break;
            }
            case ENTITY_TYPE_DUMMY:
            {
                PlayOneShotScriptObject(SCRIPT_SOUND_BULLET_HIT_GROUND_3, point.point);
                break;
            }
#ifdef GTA_NETWORK
            case ENTITY_TYPE_MULTIPLAYER:
            {
                DMAudio.PlayOneShot(((CPhysical*)victim)->m_audioEntityId, SOUND_WEAPON_HIT_PED, 1.0f);
                break;
            }
#endif
            default:
                break;
        }
    }
    else
    {
        float norm = 30.0f / info->m_fRange;
        traceTarget = (target - source) * norm + source;
        CBulletTraces::AddTrace(&source, &traceTarget, m_eWeaponType, shooter);
    }

    if (shooter == FindPlayerVehicle())
        CPad::GetPad(0)->StartShake_Distance(240, 128, FindPlayerVehicle()->GetPosition().x, FindPlayerVehicle()->GetPosition().y, FindPlayerVehicle()->GetPosition().z);

#ifdef GTA_NETWORK
    if (gIsMultiplayerGame)
    {
        cMultiGame& Game = cMultiGame::Instance();
        net::pckt_fire_instant_hit_car packet{};
        packet.pckt_size = sizeof(net::pckt_fire_instant_hit_car);
        packet.pckt_id = gtMP_PacketIDs.fire_instant_hit_car.pckt_id;
        packet.fire_source = source;
        packet.target = traceTarget;
        packet.move_speed = shooter->m_vecMoveSpeed;
        packet.shooter_id = Game.GetElementFromEntity(shooter)->GetID();
        Game.SendMessage(packet, BROADCAST_PEER_GROUPID);
    }
#endif

    return true;
}

void CWeapon::DoDoomAiming(CEntity* shooter, CVector* source, CVector* target)
{
    ASSERT(shooter != nil);
    ASSERT(source != nil);
    ASSERT(target != nil);

#ifndef FIX_BUGS
    CEntity entity; // unused
#endif

    CPed* shooterPed = (CPed*)shooter;

    int16 lastEntity;
    CEntity* entities[16];
    CWorld::FindObjectsInRange(*source, (*target - *source).Magnitude(), true, &lastEntity, 15, entities, false, true, true, false, false, false);

    float closestEntityDist = 10000.0f;
    int16 closestEntity;

    for (int32 i = 0; i < lastEntity; i++)
    {
        CEntity* victim = entities[i];
        ASSERT(victim != nil);

        if ((CEntity*)shooterPed != victim && shooterPed->CanSeeEntity(victim, DEGTORAD(22.5f)))
        {
            if (!(victim->GetStatus() == STATUS_TRAIN_MOVING || victim->GetStatus() == STATUS_TRAIN_NOT_MOVING || victim->GetStatus() == STATUS_HELI || victim->GetStatus() == STATUS_PLANE || victim->GetStatus() == STATUS_WRECKED))
            {
                float distToVictim = (shooterPed->GetPosition() - victim->GetPosition()).Magnitude2D();
                float distToVictimZ = Abs(shooterPed->GetPosition().z - victim->GetPosition().z);

                if (1.5f * distToVictimZ < distToVictim)
                {
                    float entityDist = Sqrt(SQR(distToVictim) + SQR(distToVictimZ));

                    if (entityDist < closestEntityDist)
                    {
                        closestEntityDist = entityDist;
                        closestEntity = i;
                    }
                }
            }
        }
    }

    CColPoint foundCol;
    CEntity* foundEnt;
    if (closestEntityDist < DOOMAUTOAIMING_MAXDIST && !CWorld::ProcessLineOfSight(*source, entities[closestEntity]->GetPosition(), foundCol, foundEnt, true, false, false, false, false, false, false, true))
    {
        CEntity* victim = entities[closestEntity];
        ASSERT(victim != nil);

        float distToTarget = (*target - *source).Magnitude2D();
        float distToSource = (victim->GetPosition() - *source).Magnitude2D();

        float victimZ = victim->GetPosition().z + 0.3f;
        if (victim->IsPed())
        {
            if (((CPed*)victim)->bIsDucking)
                victimZ -= 0.8f;
        }

        (*target).z = (distToTarget / distToSource) * (victimZ - (*source).z) + (*source).z;
    }
}

// VCS: done
void CWeapon::DoTankDoomAiming(CEntity* shooter, CEntity* driver, CVector* source, CVector* target)
{
    ASSERT(shooter != nil);
    ASSERT(driver != nil);
    ASSERT(source != nil);
    ASSERT(target != nil);

    CVector source2D(source->x, source->y, 0.0f);
    CVector target2D(target->x, target->y, 0.0f);

#ifndef FIX_BUGS
    CEntity entity; // unused
#endif

#ifdef GTA_NETWORK
    bool bUseMG = gIsMultiplayerGame; // peds + mg
#else
    bool bUseMG = false;
#endif

    int16 lastEntity;
    CEntity* entities[16];
    CWorld::FindObjectsInRange(*source, (*target - *source).Magnitude(), true, &lastEntity, 15, entities, false, true, bUseMG, false, false, bUseMG);

    float closestEntityDist = 10000.0f;
    int16 closestEntity;

    float normZ = (target->z - source->z) / (*target - *source).Magnitude();

    for (int32 i = 0; i < lastEntity; i++)
    {
        CEntity* victim = entities[i];

        ASSERT(victim != nil);

        if (shooter != victim && driver != victim)
        {
            if (!(victim->GetStatus() == STATUS_TRAIN_MOVING ||
                victim->GetStatus() == STATUS_TRAIN_NOT_MOVING ||
                victim->GetStatus() == STATUS_HELI ||
                victim->GetStatus() == STATUS_PLANE))
            {
                if (!(victim->IsVehicle() && victim->bRenderScorched))
                {
                    float distToVictim = (shooter->GetPosition() - victim->GetPosition()).Magnitude2D();
                    float distToVictimZ = Abs(shooter->GetPosition().z - (distToVictim * normZ + victim->GetPosition().z));

#ifdef GTA_NETWORK
                    if (gIsMultiplayerGame || (3.0f * distToVictimZ) < distToVictim)
#else
                    if ((3.0f * distToVictimZ) < distToVictim)
#endif
                    {
                        CVector victim2D(victim->GetPosition().x, victim->GetPosition().y, 0.0f);
                        if (CCollision::DistToLine(&source2D, &target2D, &victim2D) < victim->GetBoundRadius() * 3.0f &&
                            Abs(target->z - victim->GetPosition().z) < 5.0f)
                        {
                            CVector aimDir = *target - *source;
                            aimDir.Normalise();

                            CVector toVictimDir = victim->GetPosition() - *source;
                            toVictimDir.Normalise();

                            float dot = DotProduct(aimDir, toVictimDir);
                            if (dot > 0.0f)
                            {
                                float score = (1.0f - dot) * distToVictim;
                                if (score < closestEntityDist)
                                {
                                    closestEntityDist = score;
                                    closestEntity = i;
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    if (closestEntityDist < DOOMAUTOAIMING_MAXDIST)
    {
        CEntity* victim = entities[closestEntity];
        ASSERT(victim != nil);
        *target = victim->GetPosition();
    }
}

void CWeapon::DoDriveByAutoAiming(CEntity* driver, CVehicle* vehicle, CVector* source, CVector* target)
{
    ASSERT(driver != nil);
    ASSERT(source != nil);
    ASSERT(target != nil);

    int16 lastEntity;
    CEntity* peds[16];
    CWorld::FindObjectsInRange(*source, (*target - *source).Magnitude(), true, &lastEntity, 15, peds, false, false, true, false, false, true);

    float closestEntityDist = 10000.0f;
    int16 closestEntity = 0;

    for (int32 i = 0; i < lastEntity; i++)
    {
        CPed* victim = (CPed*)peds[i];
        ASSERT(victim != nil);

        if (driver != victim && !victim->DyingOrDead() && !(victim->IsPed() && victim->m_attachedTo == vehicle))
        {
            float lineDist = CCollision::DistToLine(source, target, &victim->GetPosition());

            int16 model = vehicle->GetModelIndex();
            float pedDist;
            if (model == MI_HUNTER || model == MI_SPARROW /*|| model == MI_SEASPAR*/)
            {
                float distToVictim = (victim->GetPosition() - vehicle->GetPosition()).Magnitude();
                pedDist = lineDist / Max(5.0f, distToVictim);
            }
            else
            {
                float distToVictim = (victim->GetPosition() - driver->GetPosition()).Magnitude();
                pedDist = 0.15f * distToVictim + lineDist;
            }

            if (DotProduct((*target - *source), victim->GetPosition() - *source) > 0.0f && pedDist < closestEntityDist)
            {
                closestEntity = i;
                closestEntityDist = pedDist;
            }
        }
    }

    int16 model = vehicle->GetModelIndex();
    float maxAimDistance = CAR_DRIVEBYAUTOAIMING_MAXDIST;
    if (model == MI_HUNTER)
    {
        maxAimDistance = Tan(DEGTORAD(fHunterAimingAngle));
    }
    else if (model == MI_SPARROW /*|| model == MI_SEASPAR*/)
    {
        maxAimDistance = Tan(DEGTORAD(fSeaSparrowAimingAngle));
    }

    if (closestEntityDist < maxAimDistance)
    {
        CEntity* victim = peds[closestEntity];
        ASSERT(victim != nil);

        float distToTarget = (*source - *target).Magnitude();
        float distToSource = (*source - victim->GetPosition()).Magnitude();

        CVector victimPos;
        if (victim->IsPed())
        {
            ((CPed*)victim)->GetPedBoneWorldPosition(victimPos, PED_HEAD);
        }
        else
        {
            victimPos = victim->GetPosition();
        }

        *target = (distToTarget / distToSource) * (victimPos - *source) + *source;

#ifdef GTA_NETWORK
        if (gIsMultiplayerGame)
        {
            CVector randOffset;
            randOffset.x = CGeneral::GetRandomNumberInRange(-0.15f, 0.15f);
            randOffset.y = CGeneral::GetRandomNumberInRange(-0.15f, 0.15f);
            randOffset.z = CGeneral::GetRandomNumberInRange(-0.15f, 0.15f);
            *target += randOffset;
        }
#endif
    }
}

// VCS: done
void CWeapon::Reload(void)
{
    if (m_nAmmoTotal == 0)
        return;

    if (m_nAmmoTotal >= GetInfo()->m_nAmountofAmmunition)
        m_nAmmoInClip = GetInfo()->m_nAmountofAmmunition;
    else
        m_nAmmoInClip = m_nAmmoTotal;
}

void CWeapon::Update(int32 audioEntity, CPed* pedToAdjustSound)
{
    CWeaponInfo* info = GetInfo();

    switch (m_eWeaponState)
    {
        case WEAPONSTATE_MELEE_MADECONTACT:
        {
            m_eWeaponState = WEAPONSTATE_READY;
            break;
        }

        case WEAPONSTATE_FIRING:
        {
            if (IsShotgun(m_eWeaponType) && AEHANDLE_IS_OK(audioEntity))
            {
                uint32 timePassed = m_nTimer - CWeaponInfo::ms_aReloadSampleTime[m_eWeaponType];
                if (CTimer::GetPreviousTimeInMilliseconds() < timePassed && CTimer::GetTimeInMilliseconds() >= timePassed)
                    DMAudio.PlayOneShot(audioEntity, SOUND_WEAPON_RELOAD, 0.0f);
            }

            if (CTimer::GetTimeInMilliseconds() > m_nTimer)
            {
                if (GetInfo()->m_eWeaponFire != WEAPON_FIRE_MELEE && m_nAmmoTotal == 0)
                {
                    m_eWeaponState = WEAPONSTATE_OUT_OF_AMMO;
                    CPickups::RemoveAllPickupsOfACertainWeaponGroupWithNoAmmo(m_eWeaponType);
                }
                else
                    m_eWeaponState = WEAPONSTATE_READY;
            }

            break;
        }

        case WEAPONSTATE_RELOADING:
        {
            if (AEHANDLE_IS_OK(audioEntity) && m_eWeaponType < WEAPONTYPE_TOTALWEAPONS)
            {
                CAnimBlendAssociation* reloadAssoc = nil;
                if (pedToAdjustSound)
                {
                    if (CPed::GetReloadAnim(info) && (!CWorld::Players[CWorld::PlayerInFocus].m_bFastReload || !pedToAdjustSound->IsPlayer()))
                    {
                        reloadAssoc = RpAnimBlendClumpGetAssociation(pedToAdjustSound->GetClump(), CPed::GetReloadAnim(info));
                        if (!reloadAssoc)
                        {
                            reloadAssoc = RpAnimBlendClumpGetAssociation(pedToAdjustSound->GetClump(), CPed::GetCrouchReloadAnim(info));
                        }
                    }
                }
                if (reloadAssoc && reloadAssoc->IsRunning() && reloadAssoc->blendAmount > 0.2f)
                {
                    float soundStart = 0.75f;
                    switch (info->m_AnimToPlay)
                    {
                        case ASSOCGRP_PYTHON:
                            soundStart = fReloadAnimSampleFraction[0];
                            break;
                        case ASSOCGRP_COLT:
                        case ASSOCGRP_TEC:
                            soundStart = fReloadAnimSampleFraction[1];
                            break;
                        case ASSOCGRP_UZI:
                            soundStart = fReloadAnimSampleFraction[2];
                            break;
                        case ASSOCGRP_RIFLE:
                            soundStart = fReloadAnimSampleFraction[3];
                            break;
                        case ASSOCGRP_M60:
                            soundStart = fReloadAnimSampleFraction[4];
                            break;
                        default:
                            break;
                    }
                    if (reloadAssoc->GetProgress() >= soundStart && (reloadAssoc->currentTime - reloadAssoc->timeStep) / reloadAssoc->hierarchy->totalLength < soundStart)
                        DMAudio.PlayOneShot(audioEntity, SOUND_WEAPON_RELOAD, m_eWeaponType);
                    if (CTimer::GetTimeInMilliseconds() > m_nTimer && reloadAssoc->GetProgress() < 0.9f)
                    {
                        m_nTimer = CTimer::GetTimeInMilliseconds();
                    }
                }
                else
                {
                    uint32 timePassed = m_nTimer - CWeaponInfo::ms_aReloadSampleTime[m_eWeaponType];
                    if (CTimer::GetPreviousTimeInMilliseconds() < timePassed && CTimer::GetTimeInMilliseconds() >= timePassed)
                        DMAudio.PlayOneShot(audioEntity, SOUND_WEAPON_RELOAD, m_eWeaponType);
                }
            }

            if (CTimer::GetTimeInMilliseconds() > m_nTimer)
            {
                Reload();
                m_eWeaponState = WEAPONSTATE_READY;
            }

            break;
        }
        default:
            break;
    }
}

void FireInstantHitParticles(eWeaponType nWeaponType, CVector* pvFireSource, CVector* pvTarget, uint16 nFiringRate,
    CEntity* pShooter, CVector2D* pvMoveSpeed, bool bHasChangedHeading, bool bIsShooterMoving)
{
    ASSERT(pvFireSource != nil);
    ASSERT(pvTarget != nil);

    CVector muzzleDir = *pvFireSource - *pvTarget;
    muzzleDir.Normalise();

    CVector2D ahead(muzzleDir.x, muzzleDir.y);
    ahead.Normalise();

    switch (nWeaponType)
    {
        case WEAPONTYPE_M4:
        case WEAPONTYPE_RUGER:
        case WEAPONTYPE_M60:
        case WEAPONTYPE_MINIGUN:
        case WEAPONTYPE_HELICANNON:
        {
            static uint8 counter = 0;

            if (nFiringRate >= 50 || !(++counter & 1))
            {
                CPointLights::AddLight(CPointLights::LIGHT_POINT,
                    *pvFireSource, CVector(0.0f, 0.0f, 0.0f), 5.0f,
                    1.0f, 0.8f, 0.0f, CPointLights::FOG_NONE, false);

                if (nWeaponType == WEAPONTYPE_MINIGUN)
                    CMuzzleFlashes::RegisterOne(*pvFireSource, muzzleDir, MUZZLE_FLASH_BIGGUN);
                else
                    CMuzzleFlashes::RegisterOne(*pvFireSource, muzzleDir, MUZZLE_FLASH_DEFAULT);

                CVector gunshellPos = *pvFireSource;
                gunshellPos.x -= 0.65f * ahead.x;
                gunshellPos.y -= 0.65f * ahead.y;

                CVector dir = CrossProduct(CVector(ahead.x, ahead.y, 0.0f), CVector(0.0f, 0.0f, 5.0f));
                CVector2D shellDir(dir.x, dir.y);
                shellDir.Normalise();

                CWeapon::AddGunshell(pShooter, gunshellPos, shellDir, 0.02f);
            }
            break;
        }

        case WEAPONTYPE_TEC9:
        case WEAPONTYPE_UZI:
        case WEAPONTYPE_SILENCED_INGRAM:
        case WEAPONTYPE_MP5:
        {
            CPointLights::AddLight(CPointLights::LIGHT_POINT,
                *pvFireSource, CVector(0.0f, 0.0f, 0.0f), 5.0f,
                1.0f, 0.8f, 0.0f, CPointLights::FOG_NONE, false);

            CMuzzleFlashes::RegisterOne(*pvFireSource, muzzleDir, MUZZLE_FLASH_FROM_CAR);

            CVector gunshellPos = *pvFireSource;
            gunshellPos.x -= 0.2f * ahead.x;
            gunshellPos.y -= 0.2f * ahead.y;

            CVector dir = CrossProduct(CVector(ahead.x, ahead.y, 0.0f), CVector(0.0f, 0.0f, 5.0f));
            CVector2D shellDir(dir.x, dir.y);
            shellDir.Normalise();

            CWeapon::AddGunshell(pShooter, gunshellPos, shellDir, 0.015f);
            break;
        }

        case WEAPONTYPE_COLT45:
        case WEAPONTYPE_PYTHON:
        case WEAPONTYPE_SNIPERRIFLE:
        case WEAPONTYPE_LASERSCOPE:
        {
            CPointLights::AddLight(CPointLights::LIGHT_POINT,
                *pvFireSource, CVector(0.0f, 0.0f, 0.0f), 5.0f,
                1.0f, 0.8f, 0.0f, CPointLights::FOG_NONE, false);

            CMuzzleFlashes::RegisterOne(*pvFireSource, muzzleDir, MUZZLE_FLASH_FROM_CAR);

            if (nWeaponType != WEAPONTYPE_PYTHON)
            {
                CVector gunshellPos = *pvFireSource;
                gunshellPos.x -= 0.2f * ahead.x;
                gunshellPos.y -= 0.2f * ahead.y;

                CVector dir = CrossProduct(CVector(ahead.x, ahead.y, 0.0f), CVector(0.0f, 0.0f, 5.0f));
                CVector2D shellDir(dir.x, dir.y);
                shellDir.Normalise();

                CWeapon::AddGunshell(pShooter, gunshellPos, shellDir, 0.015f);
            }
            break;
        }

        default:
            break;
    }
}

void FireInstantHitBulletImpact(CColPoint* point, CVector* source)
{
    CVector hitPos = point->point;
    CVector diff = hitPos - *source;
    float dist = diff.Magnitude();

    float offsetDist = Min(0.2f, dist * 0.1f);
    CVector smokePos = hitPos - diff * (offsetDist / dist);

    switch (point->surfaceB)
    {
        case SURFACE_GRASS:
        case SURFACE_MUD_DRY:
        case SURFACE_SAND:
        case SURFACE_SAND_BEACH:
        {
            CRGBA color(96, 57, 19, 255);
            CParticle::AddParticle(PARTICLE_FLOOR_HIT, hitPos, CVector(0.0f, 0.0f, 0.0f), nil, 0.0f, color);

            smokePos.x += CGeneral::GetRandomNumberInRange(-0.2f, 0.2f);
            smokePos.y += CGeneral::GetRandomNumberInRange(-0.2f, 0.2f);
            smokePos.z += CGeneral::GetRandomNumberInRange(-0.2f, 0.2f);
            CParticle::AddParticle(PARTICLE_BULLETHIT_SMOKE, smokePos, CVector(0.0f, 0.0f, 0.0f));
            break;
        }

        case SURFACE_WATER:
        {
            CRGBA color(68, 140, 203, 255);
            CParticle::AddParticle(PARTICLE_FLOOR_HIT, hitPos, CVector(0.0f, 0.0f, 0.0f), nil, 0.0f, color);
            CParticle::AddParticle(PARTICLE_RAIN_SPLASH, hitPos, CVector(0.0f, 0.0f, 0.0f));
            break;
        }

        default:
        {
            for (int32 i = 0; i < 10; i++)
            {
                CParticle::AddParticle(PARTICLE_SPARK, hitPos, point->normal * 0.05f);
            }

            smokePos.x += CGeneral::GetRandomNumberInRange(-0.2f, 0.2f);
            smokePos.y += CGeneral::GetRandomNumberInRange(-0.2f, 0.2f);
            smokePos.z += CGeneral::GetRandomNumberInRange(-0.2f, 0.2f);
            CParticle::AddParticle(PARTICLE_BULLETHIT_SMOKE, smokePos, CVector(0.0f, 0.0f, 0.0f));
            break;
        }
    }
}

void FireOneInstantHitRound(CVector const& source, CVector const& target, int32 damage)
{
    CColPoint point;
    CEntity* victim = nil;

    CParticle::AddParticle(PARTICLE_GUNFLASH, source, CVector(0.0f, 0.0f, 0.0f));
    CPointLights::AddLight(CPointLights::LIGHT_POINT, source, CVector(0.0f, 0.0f, 0.0f), 5.0f, 1.0f, 0.8f, 0.0f, CPointLights::FOG_NONE, false);

    CWorld::ProcessLineOfSight(source, target, point, victim, true, true, true, true, true, true, false, false, false);

    CVector tracerDir = (target - source) * 0.15f;
    CParticle::AddParticle(PARTICLE_HELI_ATTACK, source, tracerDir);

    if (victim)
    {
        if (victim->IsPed())
        {
            CPed* ped = (CPed*)victim;
            if (!ped->DyingOrDead())
            {
                CVector2D posOffset(source.x - ped->GetPosition().x, source.y - ped->GetPosition().y);
                int32 localDir = ped->GetLocalDirection(posOffset);

                if (ped->CanHitReact())
                {
                    ped->ClearAttackByRemovingAnim();
                    AnimationId hitAnim = AnimationId(ANIM_STD_HITBYGUN_FRONT + localDir);
                    if (!TheAnimManager->IsAnimPlaying(ped->GetClump(), hitAnim))
                    {
#ifdef FIX_BUGS
                        CAnimBlendAssociation* anim = ped->AddAnimation(ped->GetClump(), ASSOCGRP_STD, hitAnim);
#else
                        CAnimBlendAssociation* anim = TheAnimManager->AddAnimation(ped->GetClump(), ASSOCGRP_STD, hitAnim);
#endif
                        ASSERT(anim != nil);
                        anim->blendAmount = 0.0f;
                        anim->blendDelta = 8.0f;
                    }
                }

                ped->InflictDamage(nil, WEAPONTYPE_UZI, (float)damage, (ePedPieceTypes)point.pieceB, localDir);

                CVector bloodPos = ped->GetPosition();
                bloodPos.z += 0.8f;

                if (ped->GetIsOnScreen() && CGame::nastyGame)
                {
                    for (int32 i = 0; i < 4; i++)
                    {
                        CVector bloodDir(
                            CGeneral::GetRandomNumberInRange(-0.1f, 0.1f),
                            CGeneral::GetRandomNumberInRange(-0.1f, 0.1f),
                            CGeneral::GetRandomNumberInRange(-0.1f, 0.1f)
                        );
                        CParticle::AddParticle(PARTICLE_BLOOD, bloodPos, bloodDir);
                    }
                }
            }
        }
        else if (victim->IsVehicle())
        {
            CVehicle* veh = (CVehicle*)victim;
            veh->InflictDamage(nil, WEAPONTYPE_UZI, (float)damage, CVector(0.0f, 0.0f, 0.0f));
            // BUG ? no CGlass::WasGlassHitByBullet
        }

        switch (victim->GetType())
        {
            case ENTITY_TYPE_VEHICLE:
                DMAudio.PlayOneShot(((CPhysical*)victim)->m_audioEntityId, SOUND_WEAPON_HIT_VEHICLE, 1.0f);
                break;

            case ENTITY_TYPE_PED:
                DMAudio.PlayOneShot(((CPhysical*)victim)->m_audioEntityId, SOUND_WEAPON_HIT_PED, 1.0f);
                ((CPed*)victim)->Say(SOUND_PED_BULLET_HIT);
                break;

            case ENTITY_TYPE_OBJECT:
                PlayOneShotScriptObject(SCRIPT_SOUND_BULLET_HIT_GROUND_2, point.point);
                break;

            case ENTITY_TYPE_DUMMY:
                PlayOneShotScriptObject(SCRIPT_SOUND_BULLET_HIT_GROUND_3, point.point);
                break;

            case ENTITY_TYPE_BUILDING:
            case ENTITY_TYPE_EMPIRE:
                PlayOneShotScriptObject(SCRIPT_SOUND_BULLET_HIT_GROUND_1, point.point);
                CParticle::AddParticle(PARTICLE_SMOKE, point.point, CVector(0.0f, 0.0f, 0.01f));
                break;
        }
    }
    else
    {
        float waterZ;
        if (CWaterLevel::GetWaterLevel(target.x, target.y, target.z + 10.0f, &waterZ, false))
        {
            CVector splashPos(target.x, target.y, waterZ);
            CParticle::AddParticle(PARTICLE_BOAT_SPLASH, splashPos, CVector(0.0f, 0.0f, 0.01f));
            PlayOneShotScriptObject(SCRIPT_SOUND_BULLET_HIT_WATER, splashPos); // no sound(empty)
        }
    }
}

bool CWeapon::IsTypeMelee(void)
{
    return CWeaponInfo::GetWeaponInfo(m_eWeaponType)->m_eWeaponFire == WEAPON_FIRE_MELEE;
}

bool CWeapon::IsType2Handed(void)
{
    return m_eWeaponType == WEAPONTYPE_FLAMETHROWER || m_eWeaponType == WEAPONTYPE_HELICANNON || m_eWeaponType == WEAPONTYPE_M60 ||
           m_eWeaponType == WEAPONTYPE_M4 || IsShotgun(m_eWeaponType) ||
           m_eWeaponType == WEAPONTYPE_RUGER || m_eWeaponType == WEAPONTYPE_SNIPERRIFLE || m_eWeaponType == WEAPONTYPE_LASERSCOPE;
}

void CWeapon::MakePedsJumpAtShot(CPhysical* shooter, CVector* source, CVector* target)
{
    ASSERT(shooter != nil);
    ASSERT(source != nil);
    ASSERT(target != nil);

    float minx = Min(source->x, target->x) - 2.0f;
    float maxx = Max(source->x, target->x) + 2.0f;
    float miny = Min(source->y, target->y) - 2.0f;
    float maxy = Max(source->y, target->y) + 2.0f;
    float minz = Min(source->z, target->z) - 2.0f;
    float maxz = Max(source->z, target->z) + 2.0f;

    for (int32 i = CPools::GetPedPool()->GetSize() - 1; i >= 0; i--)
    {
        CPed* ped = CPools::GetPedPool()->GetSlot(i);

        if (ped)
        {
            if (ped->GetPosition().x > minx && ped->GetPosition().x < maxx && ped->GetPosition().y > miny && ped->GetPosition().y < maxy && ped->GetPosition().z > minz && ped->GetPosition().z < maxz)
            {
                if (ped != FindPlayerPed() && !((uint8)(ped->m_randomSeed ^ CGeneral::GetRandomNumber()) & 31))
                    ped->SetEvasiveDive(shooter, true);
            }
        }
    }
}

//bool CWeapon::HitsGround(CEntity* holder, CVector* fireSource, CEntity* aimingTo)
//{
//    ASSERT(holder != nil);
//    ASSERT(aimingTo != nil);
//
//    if (!holder->IsPed() || !((CPed*)holder)->GetSeekTarget())
//        return false;
//
//    CWeaponInfo* info = GetInfo();
//
//    CVector adjustedOffset = info->m_vecFireOffset;
//    adjustedOffset.z += 0.6f;
//
//    CVector source, target;
//    CEntity* foundEnt = nil;
//    CColPoint foundCol;
//
//    if (fireSource)
//        source = *fireSource;
//    else
//        source = holder->GetMatrix() * adjustedOffset;
//
//    CEntity* aimEntity = aimingTo ? aimingTo : ((CPed*)holder)->GetSeekTarget();
//    ASSERT(aimEntity != nil);
//
//    target = aimEntity->GetPosition();
//    target.z += 0.6f;
//
//    CWorld::ProcessLineOfSight(source, target, foundCol, foundEnt, true, false, false, false, false, false, false);
//    if (foundEnt && foundEnt->IsBuilding())
//    {
//        // That was supposed to be Magnitude, according to leftover code in assembly
//        float diff = (foundCol.point.z - source.z);
//        if (diff < 0.0f && diff > -3.0f)
//            return true;
//    }
//
//    return false;
//}

void CWeapon::BlowUpExplosiveThings(CEntity* thing)
{
#ifdef FIX_BUGS
    if (thing && thing->IsObject())
#else
    if (thing)
#endif
    {
        CObject* object = (CObject*)thing;
        int32 mi = object->GetModelIndex();
        if (IsExplosiveThingModel(mi) && !object->bHasBeenDamaged && object->IsObject())
        {
            object->bHasBeenDamaged = true;

            CExplosion::AddExplosion(object, FindPlayerPed(), EXPLOSION_BARREL, object->GetPosition() + CVector(0.0f, 0.0f, 0.5f), 100);

            if (MI_EXPLODINGBARREL == mi)
                object->m_vecMoveSpeed.z += 0.55f;
            else
                object->m_vecMoveSpeed.z += 0.45f;

            object->m_vecMoveSpeed.x += float((CGeneral::GetRandomNumber() & 255) - 128) * 0.0002f;
            object->m_vecMoveSpeed.y += float((CGeneral::GetRandomNumber() & 255) - 128) * 0.0002f;

            if (object->GetIsStatic())
            {
                object->SetIsStatic(false);
                object->AddToMovingList();
            }
        }
    }
}

bool CWeapon::HasWeaponAmmoToBeUsed(void)
{
// FIX: This is better (not bug tho)
// #if 0
    if (m_eWeaponType <= WEAPONTYPE_CHAINSAW)
// #else
//	if (CWeaponInfo::GetWeaponInfo(m_eWeaponType)->m_eWeaponFire == WEAPON_FIRE_MELEE)
// #endif
        return true;
    else
        return m_nAmmoTotal != 0;
}

bool CWeapon::IsFirearmWeapon(eWeaponType nWeaponType)
{
    switch (nWeaponType)
    {
        case WEAPONTYPE_COLT45:
        case WEAPONTYPE_PYTHON:
        case WEAPONTYPE_SHOTGUN:
        case WEAPONTYPE_SPAS12_SHOTGUN:
        case WEAPONTYPE_STUBBY_SHOTGUN:
        case WEAPONTYPE_TEC9:
        case WEAPONTYPE_UZI:
        case WEAPONTYPE_SILENCED_INGRAM:
        case WEAPONTYPE_MP5:
        case WEAPONTYPE_M4:
        case WEAPONTYPE_RUGER:
        case WEAPONTYPE_SNIPERRIFLE:
        case WEAPONTYPE_LASERSCOPE:
        case WEAPONTYPE_ROCKETLAUNCHER:
        case WEAPONTYPE_FLAMETHROWER:
        case WEAPONTYPE_M60:
        case WEAPONTYPE_MINIGUN:
            return true;
    }
    return false;
}

bool CWeapon::IsOneHandedWeapon(eWeaponType nWeaponType)
{
    return nWeaponType != WEAPONTYPE_UZI
        && nWeaponType != WEAPONTYPE_SHOTGUN
        && nWeaponType != WEAPONTYPE_SPAS12_SHOTGUN
        && nWeaponType != WEAPONTYPE_STUBBY_SHOTGUN
        && nWeaponType != WEAPONTYPE_M4
        && nWeaponType != WEAPONTYPE_RUGER
        && nWeaponType != WEAPONTYPE_SNIPERRIFLE
        && nWeaponType != WEAPONTYPE_LASERSCOPE
        && nWeaponType != WEAPONTYPE_M60
        && nWeaponType != WEAPONTYPE_MINIGUN
        && nWeaponType != WEAPONTYPE_ROCKETLAUNCHER
        && nWeaponType != WEAPONTYPE_FLAMETHROWER;
}

bool CWeapon::IsTypeFirearms()
{
    return IsFirearmWeapon(m_eWeaponType); // inlined
}

bool CPed::IsPedDoingDriveByShooting(void)
{
#ifdef FIX_BUGS
    if (FindPlayerPed() == this && CWeaponInfo::GetWeaponInfo(GetWeapon()->m_eWeaponType)->m_nWeaponSlot == WEAPONSLOT_SUBMACHINEGUN)
    {
#else
    if (FindPlayerPed() == this && GetWeapon()->m_eWeaponType == WEAPONTYPE_UZI)
    {
#endif
        if (TheCamera.Cams[TheCamera.ActiveCam].LookingLeft || TheCamera.Cams[TheCamera.ActiveCam].LookingRight)
            return true;
    }
    return false;
}

bool CWeapon::ProcessLineOfSight(CVector const& point1, CVector const& point2, CColPoint& point, CEntity*& entity, eWeaponType type, CEntity* shooter, bool checkBuildings, bool checkVehicles, bool checkPeds, bool checkObjects, bool checkDummies, bool ignoreSeeThrough, bool ignoreSomeObjects, bool checkMultiplayer)
{
    return CWorld::ProcessLineOfSight(point1, point2, point, entity, checkBuildings, checkVehicles, checkPeds, checkObjects, checkDummies, false, ignoreSomeObjects, true, checkMultiplayer);
}


void CWeapon::CheckForShootingVehicleOccupant(CEntity** victim, CColPoint* point, eWeaponType weapon, CVector const& source, CVector const& target)
{
    if (!(*victim)->IsVehicle())
        return;

    CColSphere headSphere;

    CVehicle* veh = (CVehicle*)*victim;
    CColPoint origPoint(*point);
    float radius = 1.0f;
    bool found = false;
    CColLine shootLine(source, target);

    if (veh->pDriver && veh->pDriver->bCanBeShotInVehicle)
    {
        CVector pos(0.f, 0.f, 0.f);
        veh->pDriver->TransformToNode(pos, PED_HEAD);
        headSphere.Set(0.2f, pos + CVector(0.f, 0.f, 0.1f), 0, PEDPIECE_HEAD);
        if (CCollision::ProcessLineSphere(shootLine, headSphere, *point, radius))
        {
            *victim = veh->pDriver;
            found = true;
        }
    }

    for (int i = 0; i < ARRAY_SIZE(veh->pPassengers); i++)
    {
        CPed* passenger = veh->pPassengers[i];
        if (passenger && passenger->bCanBeShotInVehicle)
        {
            CVector pos(0.f, 0.f, 0.f);
            passenger->TransformToNode(pos, PED_HEAD);
            headSphere.Set(0.2f, pos + CVector(0.f, 0.f, 0.1f), 0, PEDPIECE_HEAD);
            if (CCollision::ProcessLineSphere(shootLine, headSphere, *point, radius))
            {
                *victim = passenger;
                found = true;
            }
        }
    }
    if (veh->IsCar())
    {
        CVector distVec = target - source;
        if (DotProduct(distVec, veh->GetForward()) < 0.0f && DotProduct(distVec, veh->GetUp()) <= 0.0f)
        {
            CColModel* colModel = veh->GetColModel();
            if (colModel->numTriangles > 0)
            {
                bool passesGlass = false;
                CMatrix invVehMat;
                Invert(veh->GetMatrix(), invVehMat);
                shootLine.p0 = invVehMat * shootLine.p0;
                shootLine.p1 = invVehMat * shootLine.p1;
                CCollision::CalculateTrianglePlanes(colModel);
                for (int i = 0; i < colModel->numTriangles; i++)
                {
                    if (colModel->triangles[i].surface == SURFACE_GLASS &&
                        CCollision::TestLineTriangle(shootLine, colModel->vertices, colModel->triangles[i], colModel->trianglePlanes[i]))
                    {
                        passesGlass = true;
                        break;
                    }
                }
                CAutomobile* car = (CAutomobile*)veh;

                // No need to damage windscreen if there isn't one.
                if (passesGlass && car->Damage.ProgressPanelDamage(VEHPANEL_WINDSCREEN))
                {
                    if (car->Damage.GetPanelStatus(VEHPANEL_WINDSCREEN) == PANEL_STATUS_SMASHED2)
                        car->Damage.ProgressPanelDamage(VEHPANEL_WINDSCREEN);

                    car->SetPanelDamage(CAR_WINDSCREEN, VEHPANEL_WINDSCREEN, true);
                    DMAudio.PlayOneShot(veh->m_audioEntityId, SOUND_CAR_WINDSHIELD_CRACK, 0.f);
                }
            }
        }
    }

    if (!found)
    {
        *victim = veh;
        *point = origPoint;
    }
}

#ifdef COMPATIBLE_SAVES
#define CopyFromBuf(buf, data) \
    memcpy(&data, buf, sizeof(data)); \
    SkipSaveBuf(buf, sizeof(data));
#define CopyToBuf(buf, data) \
    memcpy(buf, &data, sizeof(data)); \
    SkipSaveBuf(buf, sizeof(data));
void CWeapon::Save(uint8*& buf)
{
    CopyToBuf(buf, m_eWeaponType);
    CopyToBuf(buf, m_eWeaponState);
    CopyToBuf(buf, m_nAmmoInClip);
    CopyToBuf(buf, m_nAmmoTotal);
    CopyToBuf(buf, m_nTimer);
    CopyToBuf(buf, m_bAddRotOffset);
    ZeroSaveBuf(buf, 3);
}

void CWeapon::Load(uint8*& buf)
{
    CopyFromBuf(buf, m_eWeaponType);
    CopyFromBuf(buf, m_eWeaponState);
    CopyFromBuf(buf, m_nAmmoInClip);
    CopyFromBuf(buf, m_nAmmoTotal);
    CopyFromBuf(buf, m_nTimer);
    CopyFromBuf(buf, m_bAddRotOffset);
    SkipSaveBuf(buf, 3);
}

#undef CopyFromBuf
#undef CopyToBuf
#endif
