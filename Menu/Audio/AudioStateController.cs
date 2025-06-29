using UnityEngine;
using UnityEngine.Audio;

public class AudioStateController : MonoBehaviour
{
    [SerializeField] private AudioMixerSnapshot muffled;
    [SerializeField] private AudioMixerSnapshot clean;
    [SerializeField] private float transitionTime = 1f;

    #region Unity Callbacks

    private void Start()
    {
        if (muffled != null)
            muffled.TransitionTo(0f);
    }
#endregion

    #region Mixer Controls

    public void PlayClean()
    {
        if (clean != null)
            clean.TransitionTo(transitionTime);
    }

    public void ResetToMuffled()
    {
        if (muffled != null)
            muffled.TransitionTo(0f);
    }

    #endregion
}
