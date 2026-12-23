package com.swordfish.lemuroid.ext.feature.savesync

import com.sun.net.httpserver.HttpServer
import org.junit.After
import org.junit.Assert.assertEquals
import org.junit.Assert.assertNull
import org.junit.Assert.assertThrows
import org.junit.Assert.assertTrue
import org.junit.Before
import org.junit.Test
import java.net.InetAddress
import java.net.InetSocketAddress
import java.net.URLDecoder

/** The sign-in with a code, against a stand-in for Google that gives its documented answers. */
class GoogleDeviceSignInTest {
    private val server = HttpServer.create(InetSocketAddress(InetAddress.getLoopbackAddress(), 0), 0)
    private var status = 200
    private var answer = ""
    private var sent = emptyMap<String, String>()
    private var authorization: String? = null
    private lateinit var signIn: GoogleDeviceSignIn

    @Before
    fun start() {
        server.createContext("/") { exchange ->
            authorization = exchange.requestHeaders.getFirst("Authorization")
            sent =
                exchange.requestBody
                    .bufferedReader()
                    .readText()
                    .split('&')
                    .filter { '=' in it }
                    .associate { it.substringBefore('=') to URLDecoder.decode(it.substringAfter('='), "UTF-8") }
            val bytes = answer.toByteArray()
            exchange.sendResponseHeaders(status, bytes.size.toLong())
            exchange.responseBody.use { it.write(bytes) }
        }
        server.start()
        val url = "http://127.0.0.1:${server.address.port}"
        signIn = GoogleDeviceSignIn("id", "secret", url, "$url/userinfo")
    }

    @After
    fun stop() = server.stop(0)

    private val code = GoogleDeviceSignIn.Code("device", "ABCD-EFGH", "https://www.google.com/device", 0, 5)

    private fun answers(
        newStatus: Int,
        json: String,
    ) {
        status = newStatus
        answer = json
    }

    @Test
    fun givesTheCodeToType() {
        answers(
            200,
            """{"device_code":"d","user_code":"GQVQ-JKEC","verification_url":"https://www.google.com/device","expires_in":1800,"interval":7}""",
        )
        val code = signIn.requestCode()
        assertEquals("GQVQ-JKEC", code.userCode)
        assertEquals("https://www.google.com/device", code.pageUrl)
        assertEquals(7, code.intervalSeconds)
        assertTrue(code.expiresAt > System.currentTimeMillis() + 1_700_000)
        assertEquals("email https://www.googleapis.com/auth/drive.appdata", sent["scope"])
    }

    @Test
    fun waitsAsGoogleAsks() {
        answers(428, """{"error":"authorization_pending"}""")
        assertEquals(GoogleDeviceSignIn.Answer.NotYet, signIn.check(code))
        answers(403, """{"error":"slow_down"}""")
        assertEquals(GoogleDeviceSignIn.Answer.TooOften, signIn.check(code))
        answers(503, "busy")
        assertEquals(GoogleDeviceSignIn.Answer.NotYet, signIn.check(code))
        answers(403, """{"error":"access_denied"}""")
        assertEquals(GoogleDeviceSignIn.Answer.Refused("access_denied"), signIn.check(code))
    }

    @Test
    fun acceptsOnlyDriveAccess() {
        val token = """"access_token":"a","refresh_token":"r","expires_in":3600"""
        answers(200, """{$token,"scope":"openid https://www.googleapis.com/auth/userinfo.email"}""")
        assertEquals(GoogleDeviceSignIn.Answer.Refused("no_drive_access"), signIn.check(code))
        answers(200, """{$token,"scope":"openid https://www.googleapis.com/auth/drive.appdata"}""")
        val allowed = signIn.check(code) as GoogleDeviceSignIn.Answer.Allowed
        assertEquals("r", allowed.token.refreshToken)
        assertEquals("device", sent["device_code"])
        assertEquals("secret", sent["client_secret"])
    }

    @Test
    fun renewsTheToken() {
        answers(200, """{"access_token":"b","expires_in":3600}""")
        val token = signIn.refresh("r")
        assertEquals("b", token.accessToken)
        assertNull(token.refreshToken)
        assertEquals("refresh_token", sent["grant_type"])
        answers(400, """{"error":"invalid_grant"}""")
        val refused = assertThrows(GoogleDeviceSignIn.RefusedException::class.java) { signIn.refresh("r") }
        assertEquals("invalid_grant", refused.error)
    }

    @Test
    fun readsTheEmail() {
        answers(200, """{"email":"player@example.com"}""")
        assertEquals("player@example.com", signIn.email("a"))
        assertEquals("Bearer a", authorization)
        answers(401, "{}")
        assertNull(signIn.email("a"))
    }
}
