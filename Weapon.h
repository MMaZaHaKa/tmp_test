#pragma once

#include "WeaponType.h"

#define CAR_DRIVEBYAUTOAIMING_MAXDIST (2.5f)
#define BULLET_WATER_OFFSET (6.2f)
#define DOOMAUTOAIMING_MAXDIST (9000.0f)
#define LASER_SCOPE_DOT_MIN_SIZE (3.0f)
#define LASER_SCOPE_DOT_MAX_SIZE (8.0f)

class CEntity;
class CPhysical;
class CVehicle;
class CPed;
struct CColPoint;
class CWeaponInfo;

class CWeapon
{
public:
    int32 field_0;
    eWeaponType m_eWeaponType;
    eWeaponState m_eWeaponState;
    int32 m_nAmmoInClip;
    int32 m_nAmmoTotal;
    uint32 m_nTimer;
    bool m_bAddRotOffset;

    static bool bPhotographHasBeenTaken;

    CWeapon()
    {
        m_bAddRotOffset = false;
    }
    CWeapon(eWeaponType type, int32 ammo);

    CWeaponInfo* GetInfo();

    void Initialise(eWeaponType type, int32 ammo);
    void Shutdown();

    bool Fire(CEntity* shooter, CVector* fireSource);
    bool FireFromCar(CVehicle* shooter, bool left, bool right);
    bool FireMelee(CEntity* shooter, CVector& fireSource);
    bool FireInstantHit(CEntity* shooter, CVector* fireSource, CEntity* targetEntity, CVector* targetPos);
    bool FireShotgun(CEntity* shooter, CVector* fireSource);
    bool FireProjectile(CEntity* shooter, CVector* fireSource, float power);
    bool FireAreaEffect(CEntity* shooter, CVector* fireSource);
    bool FireSniper(CEntity* shooter);
    bool FireM16_1stPerson(CEntity* shooter);
    bool FireInstantHitFromCar(CVehicle* shooter, bool left, bool right);
    bool TakePhotograph(CEntity* shooter);
    void DoBulletImpact(CEntity* shooter, CEntity* victim, CVector* source, CVector* target, CColPoint* point, CVector2D ahead);
    bool CheckBulletWaterCollision(CVector const& source, CVector const& target, CColPoint& point, bool hasHitSomething);
    bool LaserScopeDot(CVector* pOutScreenCoords, float* pOutSize);
    void Reload(void);
    void Update(int32 audioEntity, CPed* pedToAdjustSound);
    bool IsTypeMelee(void);
    bool IsType2Handed(void);
    bool HasWeaponAmmoToBeUsed(void);
    bool IsTypeFirearms();
    //bool HitsGround(CEntity* holder, CVector* fireSource, CEntity* aimingTo);

    // statics
    static void InitialiseWeapons(void);
    static void ShutdownWeapons(void);
    static void UpdateWeapons(void);

    static void DoDoomAiming(CEntity* shooter, CVector* source, CVector* target);
    static void DoTankDoomAiming(CEntity* shooter, CEntity* driver, CVector* source, CVector* target);
    static void DoDriveByAutoAiming(CEntity* driver, CVehicle* vehicle, CVector* source, CVector* target);
    static void GenerateFlameThrowerParticles(CVector pos, CVector dir);
    static void AddGunFlashBigGuns(CVector start, CVector dir);
    static void AddGunshell(CEntity* shooter, CVector const& source, CVector2D const& direction, float size);
    static void DoShotgunFire(eWeaponType type, CEntity* shooter, CVector* fireSource, bool bHasQuadDamage, CVector* pvPos, float fAngle);
    static void MakePedsJumpAtShot(CPhysical* shooter, CVector* source, CVector* target);
    static void BlowUpExplosiveThings(CEntity* thing);
    static bool IsShotgun(int32 weapon) { return weapon == WEAPONTYPE_SHOTGUN || weapon == WEAPONTYPE_SPAS12_SHOTGUN || weapon == WEAPONTYPE_STUBBY_SHOTGUN; }
    static bool IsFirearmWeapon(eWeaponType nWeaponType);
    static bool IsOneHandedWeapon(eWeaponType nWeaponType);
    static bool ProcessLineOfSight(CVector const& point1, CVector const& point2, CColPoint& point, CEntity*& entity, eWeaponType type, CEntity* shooter, bool checkBuildings, bool checkVehicles, bool checkPeds, bool checkObjects, bool checkDummies, bool ignoreSeeThrough, bool ignoreSomeObjects, bool checkMultiplayer);
    static void CheckForShootingVehicleOccupant(CEntity** victim, CColPoint* point, eWeaponType weapon, CVector const& source, CVector const& target);

#ifdef COMPATIBLE_SAVES
    void Save(uint8*& buf);
    void Load(uint8*& buf);
#endif
};
VALIDATE_SIZE(CWeapon, 0x18); // 0x1C ps2 miami

void FireInstantHitParticles(eWeaponType nWeaponType, CVector* pvFireSource, CVector* pvTarget, uint16 nFiringRate, CEntity* pShooter, CVector2D* pvMoveSpeed, bool bHasChangedHeading, bool bIsShooterMoving);
void FireInstantHitBulletImpact(CColPoint* point, CVector* source);
void FireOneInstantHitRound(CVector const& source, CVector const& target, int32 damage);

#ifdef FREE_CAM
bool
Find3rdPersonCamTargetVectorFromCachedVectors(float dist, CVector pos, CVector& source, CVector& target, CVector camSource, CVector camFront, CVector camUp);
#endif
