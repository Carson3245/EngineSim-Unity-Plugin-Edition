using UnityEngine;
using UnityEngine.Audio;

public class AudioStateController : MonoBehaviour
{
    [SerializeField] private AudioMixerSnapshot muffled;
    [SerializeField] private AudioMixerSnapshot clean;
    [SerializeField] private float transitionTime = 1f;

    private void Start()
    {
        if (muffled != null)
            muffled.TransitionTo(0f);
    }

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
}
