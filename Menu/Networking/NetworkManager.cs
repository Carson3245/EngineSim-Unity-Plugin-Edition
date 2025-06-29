using UnityEngine;
using UnityEngine.UI;
using UnityEngine.SceneManagement;
using Photon.Pun;
using Photon.Realtime;
using TMPro;


public class NetworkManager : MonoBehaviourPunCallbacks
{

    [Header("Referências de UI")]
    [SerializeField] private TMP_Text statusText;              // Texto de status da conexão
    [SerializeField] private TMP_InputField roomInputField;    // Campo onde o jogador digita o nome da sala
    [SerializeField] private TMP_InputField playerNameField;   // Campo para nome do jogador

    [Header("Configurações")]
    [SerializeField] private byte maxPlayersPerRoom = 4;       // Máximo de jogadores por sala
    [SerializeField] private string lobbySceneName = "Lobby";  // Nome da cena do lobby
    [SerializeField] private string menuSceneName = "MainMenu"; // Cena inicial


    #region Unity Callbacks
    private void Start()
    {

        // Define o nome do jogador, se houver campo
        if (playerNameField != null && !string.IsNullOrEmpty(playerNameField.text))
            PhotonNetwork.NickName = playerNameField.text;
        else
            PhotonNetwork.NickName = "Player" + Random.Range(1000, 9999);

        // Conecta ao servidor Photon
        if (!PhotonNetwork.IsConnected)
        {
            statusText.text = "Conectando ao servidor...";
            PhotonNetwork.AutomaticallySyncScene = true;
            PhotonNetwork.ConnectUsingSettings();

        }
    }
    #endregion


    #region BOTÕES — Métodos públicos para UI
    public void SetPlayerName(string name)
    {
        PhotonNetwork.NickName = name;
    }

    public void OnClick_CreateRoom()
    {
        string roomName = roomInputField != null ? roomInputField.text : "Sala" + Random.Range(0, 1000);
        if (string.IsNullOrWhiteSpace(roomName))
        {
            statusText.text = "Digite um nome para a sala.";
            return;
        }

        RoomOptions options = new RoomOptions { MaxPlayers = maxPlayersPerRoom };
        PhotonNetwork.CreateRoom(roomName, options);
        statusText.text = "Criando sala...";
    }

    public void OnClick_JoinRoom()
    {
        string roomName = roomInputField != null ? roomInputField.text : "";
        if (string.IsNullOrWhiteSpace(roomName))
        {
            statusText.text = "Digite o nome da sala.";
            return;
        }

        PhotonNetwork.JoinRoom(roomName);
        statusText.text = "Entrando na sala...";
    }

    public void OnClick_JoinRandom()
    {
        PhotonNetwork.JoinRandomRoom();
        statusText.text = "Procurando sala aleatória...";
    }

    public void OnClick_LeaveRoom()
    {
        PhotonNetwork.LeaveRoom();
        statusText.text = "Saindo da sala...";
    }
    #endregion

    #region CALLBACKS do Photon
    public override void OnConnectedToMaster()
    {
        statusText.text = "Conectado ao servidor Photon.";
    }

    public override void OnDisconnected(DisconnectCause cause)
    {
        statusText.text = $"Desconectado: {cause}";
    }

    public override void OnCreateRoomFailed(short returnCode, string message)
    {
        statusText.text = $"Erro ao criar sala: {message}";
    }

    public override void OnJoinRoomFailed(short returnCode, string message)
    {
        statusText.text = $"Erro ao entrar na sala: {message}";
    }

    public override void OnJoinRandomFailed(short returnCode, string message)
    {
        statusText.text = "Nenhuma sala disponível. Criando nova sala...";
        PhotonNetwork.CreateRoom(null, new RoomOptions { MaxPlayers = maxPlayersPerRoom });
    }

    public override void OnJoinedRoom()
    {
        statusText.text = "Entrou na sala!";
        PhotonNetwork.LoadLevel(lobbySceneName);
    }

    public override void OnLeftRoom()
    {
        statusText.text = "Saiu da sala.";
        SceneManager.LoadScene(menuSceneName);
    }

    public override void OnPlayerEnteredRoom(Player newPlayer)
    {
        statusText.text = $"{newPlayer.NickName} entrou na sala.";
    }
    #endregion
}
