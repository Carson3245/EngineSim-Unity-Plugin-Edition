using UnityEngine;
using UnityEngine.Video;
using UnityEngine.SceneManagement;

public class SplashScreenPlayer : MonoBehaviour
{
    [SerializeField] private VideoPlayer videoPlayer;
    [SerializeField] private string cenaProxima = "testmap"; // Troque pelo nome da sua cena


    #region Unity Callbacks

    private void Start()
    {
        // Comea a reproduzir o vdeo
        videoPlayer.loopPointReached += OnVideoFinished;
        videoPlayer.Play();
    }

    private void OnVideoFinished(VideoPlayer vp)
    {
        // Quando terminar, vai pra prxima cena
        SceneManager.LoadScene(cenaProxima);
    }

    #endregion

}
