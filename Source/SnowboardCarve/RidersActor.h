#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Company.h"
#include "LiftRide.h"
#include "Nearby.h"
#include "PhotoCrew.h"
#include "Ghosts.h"
#include "Riders.h"
#include "Voices.h"
#include "RidersActor.generated.h"

class AScenery;
class UProceduralMeshComponent;

/**
 * The other people on the hill, from BoardSim/core/Riders.h: one mesh made afresh each frame, plainer
 * unseen bodies that cast the shadows of those nearby, and another mesh with everybody's tracks, which changes only now and then. The ghost of the
 * player's own best ride, from BoardSim/core/Ghosts.h, is in the first of them.
 */
UCLASS()
class ARiders : public AActor
{
	GENERATED_BODY()

public:
	ARiders();

	/** For a new course, once its scenery stands. Call Clear before either is replaced. */
	void Build(const board::Course& Course, const AScenery& Scenery);
	void Clear();
	/** With bEmpty nobody else is about: in a lesson, or with friends, whose hills would each have other people on them. Only free rides leave a ghost. With bRivals, three race the player where there is a start line. */
	void Restart(const board::State& State, bool bEmpty, bool bFree, bool bRivals = false);
	/** The snow was put back as it was at a saved spot, RideSeconds into the ride. */
	void Restored(const board::State& State, double RideSeconds);

	/** Whether somebody other than the owner is playing. Their best rides are not kept. Before a new ride starts. */
	void SetVisiting(bool bVisiting);
	const board::Ghosts* GetGhosts() const { return Ghosts.Get(); }

	/** After each step of the ride, for the ghost. */
	void StepGhost(const board::State& State, const board::Input& Input, bool bGoofy, bool bShow, double StepSeconds);
	/** After each step of the ride. True when the player has just ridden into somebody. A brush only tips State a little. */
	bool Step(board::State& State, const board::Tuning& Tuning, const board::Ground& Ground, board::Snow& Snow, double StepSeconds);
	/** Moves friends on by a step. Now is the clock that their messages are timed by. */
	void StepFriends(board::Company& Friends, board::Snow& Snow, double Now, double StepSeconds);
	/** The ride ends here, though the player goes on: they take the lift. */
	void EndRide() { KeepGhosts(); }
	/** The player was put somewhere else at once, by the lift, or, with bFell, above the gap they fell into, and a race goes on. */
	void Moved(const board::State& State, bool bFell = false);
	/** One of the photographers pressed the button. */
	void Took(const board::Photo& Photo) { Crew.took(Photo); }
	/** Once a frame, before Draw: whoever shares the chair with the player. */
	void PoseBeside(const board::LiftRide& Lift, const board::Tuning& Tuning, double DeltaSeconds);
	/** Once a frame, with the camera in its place and before the snow is drawn. Blend is how far the frame is between the last two steps. Friends may be null. */
	void Draw(board::Snow& Snow, board::Company* Friends, const FVector& Eye, const FVector& Way, double DeltaSeconds, double Blend);
	/** The snowcats, or null where there are none. */
	const board::Groomer* GetGroomer() const { return Riders ? Riders->groomer.get() : nullptr; }
	/** Everybody else on the hill, for the ears. Friends may be null. */
	std::vector<board::Other> GetNearby(const board::Company* Friends) const { return board::nearby(Riders.Get(), Friends); }
	/** What the other people are saying, for the ears. */
	const board::Voices& GetVoices() const { return Voices; }
	/** Once a frame while somebody in a scene talks aloud, so that nobody else starts. */
	void GiveWay() { Voices.giveWay(); }
	/** For a mission, which brings people of its own. Null before the first course. */
	board::Riders* GetPeople() { return Riders.Get(); }

protected:
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	const board::Course* Hill = nullptr;
	TUniquePtr<board::Riders> Riders;
	TUniquePtr<rider::Animator> Beside; // null while nobody shares the chair
	board::State BesideState;
	rider::Outfit BesideWears;
	int32 BesideSeed = 0;
	/** The rest of the party, in the chairs behind. */
	struct FSeated
	{
		rider::Animator Body;
		board::State State;
		rider::Outfit Wears;
	};
	TArray<TUniquePtr<FSeated>> Behind;
	board::Voices Voices;
	TUniquePtr<board::Ghosts> Ghosts; // stays for every course
	void KeepGhosts();
	void KeepLines();
	void KeepNew();
	int32 TrackVersion = -1;

	/** What one piece of a mesh is filled with. */
	struct FCorners
	{
		TArray<FVector> Points, Normals;
		TArray<FColor> Colors;
	};
	TArray<FCorners> Corners; // kept only to save making them again

	/** How many pieces a mesh has, and how many of them are seen. */
	struct FPieces
	{
		int32 Made = 0, Shown = 0;
	};
	void Show(UProceduralMeshComponent* Mesh, const board::Shape& Shape, FPieces& Pieces);
	void ShowRows(UProceduralMeshComponent* Mesh, int32 Across, const std::vector<std::array<unsigned, 2>>& Strips, FPieces& Pieces);
	template <class CornerType, class JoinType>
	void Fill(UProceduralMeshComponent* Mesh, FPieces& Pieces, int32 Used, int32 Size, const CornerType& Corner, const JoinType& Join);

	FPieces PeoplePieces, TrackPieces, FarTrackPieces, CastPieces;
	board::PhotoCrew Crew;
	UPROPERTY() TObjectPtr<const AScenery> Land;
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> People;
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> Tracks;	 // near ones, with their banks
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> FarTracks; // plain bands
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> Cast; // never seen, only casts the shadows of those near the camera
};
